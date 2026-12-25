#include "ffmpeg_video.h"
#include "gex/platform/input.h"
#include "gex/platform/timer.h"
#include "gex/platform/video.h"
#include "pcm_output.h"
#ifdef GEX_ENABLE_TOUCH_CONTROLS
extern "C" int gex_touch_is_skip_pressed(void);
#endif
#ifdef __ANDROID__
#include "android/touch_input.h"
#include <android/log.h>
#endif

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/frame.h>
#include <libavutil/pixfmt.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

extern "C" {
extern volatile int gGameMainLoopState;
}

namespace {

std::atomic<bool> g_cancel_video{false};

void log_fmv_error(const char *msg, const char *arg, int err = 0) {
    char errbuf[128] = {};
    if (err < 0)
        av_strerror(err, errbuf, sizeof(errbuf));
#ifdef __ANDROID__
    if (err < 0)
        __android_log_print(ANDROID_LOG_ERROR, "GexFMV", "%s: %s (%s)", msg, arg ? arg : "", errbuf);
    else
        __android_log_print(ANDROID_LOG_ERROR, "GexFMV", "%s: %s", msg, arg ? arg : "");
#else
    if (err < 0)
        std::fprintf(stderr, "%s: %s (%s)\n", msg, arg ? arg : "", errbuf);
    else
        std::fprintf(stderr, "%s: %s\n", msg, arg ? arg : "");
#endif
}

void log_fmv_info(const char *msg, const char *arg) {
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "GexFMV", "%s: %s", msg, arg ? arg : "");
#else
    (void)msg;
    (void)arg;
#endif
}

void sleep_playback_ms(int ms) {
#ifdef __EMSCRIPTEN__
    gex_sleep(static_cast<std::uint32_t>(ms > 0 ? ms : 0));
#else
    if (ms > 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#endif
}

int fold_ascii(unsigned char ch) {
    return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
}

bool equal_folded(const std::string &left, const std::string &right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
               return fold_ascii(static_cast<unsigned char>(a)) == fold_ascii(static_cast<unsigned char>(b));
           });
}

std::string resolve_video_path(const char *raw_path) {
    if (!raw_path || !*raw_path)
        return {};

    std::string normalized(raw_path);
    std::replace(normalized.begin(), normalized.end(), '\\', '/');

    std::error_code ec;
    if (std::filesystem::is_regular_file(normalized, ec))
        return normalized;

    std::vector<std::string> parts;
    std::size_t pos = 0;
    const bool absolute = !normalized.empty() && normalized[0] == '/';
    while (pos < normalized.size()) {
        while (pos < normalized.size() && normalized[pos] == '/')
            ++pos;
        if (pos >= normalized.size())
            break;
        std::size_t end = normalized.find('/', pos);
        if (end == std::string::npos)
            end = normalized.size();
        parts.push_back(normalized.substr(pos, end - pos));
        pos = end;
    }
    if (parts.empty())
        return {};

    std::filesystem::path current = absolute ? std::filesystem::path("/") : std::filesystem::path(".");
    for (const auto &part : parts) {
        const auto direct = current / part;
        ec.clear();
        if (std::filesystem::exists(direct, ec)) {
            current = direct;
            continue;
        }
        ec.clear();
        std::filesystem::directory_iterator it(current, ec);
        if (ec)
            return {};
        std::string matched;
        for (const std::filesystem::directory_iterator end_it; it != end_it; it.increment(ec)) {
            if (ec)
                return {};
            const std::string name = it->path().filename().string();
            if (equal_folded(part, name)) {
                matched = name;
                break;
            }
        }
        if (matched.empty())
            return {};
        current /= matched;
    }

    ec.clear();
    return std::filesystem::is_regular_file(current, ec) ? current.string() : std::string{};
}

class AudioRingBuffer {
  public:
    explicit AudioRingBuffer(std::size_t initial_capacity = 262144) : data(initial_capacity) {}

    void push(const std::uint8_t *src, std::size_t count) {
        if (!src || count == 0)
            return;
        std::lock_guard<std::mutex> lock(mutex);
        if (size + count > data.size()) {
            std::size_t new_cap = data.size();
            while (new_cap < size + count)
                new_cap *= 2;
            std::vector<std::uint8_t> grown(new_cap);
            const std::size_t first = std::min(size, data.size() - head);
            if (first > 0)
                std::memcpy(grown.data(), data.data() + head, first);
            if (size > first)
                std::memcpy(grown.data() + first, data.data(), size - first);
            data.swap(grown);
            head = 0;
            tail = size;
        }
        const std::size_t first = std::min(count, data.size() - tail);
        std::memcpy(data.data() + tail, src, first);
        if (count > first)
            std::memcpy(data.data(), src + first, count - first);
        tail = (tail + count) % data.size();
        size += count;
    }

    std::size_t queued_bytes() const {
        std::lock_guard<std::mutex> lock(mutex);
        return size;
    }

    static void mix_callback(void *userdata, std::uint8_t *stream, std::size_t length) {
        auto *self = static_cast<AudioRingBuffer *>(userdata);
        std::lock_guard<std::mutex> lock(self->mutex);
        const std::size_t to_copy = std::min(length, self->size);
        if (to_copy > 0) {
            const std::size_t first = std::min(to_copy, self->data.size() - self->head);
            std::memcpy(stream, self->data.data() + self->head, first);
            if (to_copy > first)
                std::memcpy(stream + first, self->data.data(), to_copy - first);
            self->head = (self->head + to_copy) % self->data.size();
            self->size -= to_copy;
        }
        if (to_copy < length)
            std::memset(stream + to_copy, 0, length - to_copy);
    }

  private:
    mutable std::mutex mutex;
    std::vector<std::uint8_t> data;
    std::size_t head{0};
    std::size_t tail{0};
    std::size_t size{0};
};

bool is_skip_input_pressed(gex::VideoWindow *window) {
    if (!window)
        return false;
    auto &kb = window->keyboard();
    static constexpr unsigned skip_keys[] = {0x1b, 0x0d, 0x20}; // Escape, Return, Space
    for (unsigned key : skip_keys) {
        if ((kb.async_state(key) & 0x8000) != 0)
            return true;
    }
    if (window->gamepad_skip_pressed())
        return true;
    GexJoystickState joy{};
    if (gex_read_joystick(0, &joy) && joy.buttons != 0)
        return true;
#ifdef GEX_ENABLE_TOUCH_CONTROLS
    if (gex_touch_is_skip_pressed())
        return true;
#endif
#ifdef __ANDROID__
    if (gex::android::consume_back_trigger())
        return true;
#endif
    return false;
}

bool poll_playback_control(gex::VideoWindow *window, bool &skip_was_held, bool &stopped_by_user) {
    if (g_cancel_video.load(std::memory_order_relaxed) || gGameMainLoopState >= 2) {
        stopped_by_user = true;
        return false;
    }
    if (!window->pump()) {
        gGameMainLoopState = 2;
        stopped_by_user = true;
        return false;
    }
    const bool skip_now = is_skip_input_pressed(window);
    if (skip_was_held) {
        if (!skip_now)
            skip_was_held = false;
    } else if (skip_now) {
        stopped_by_user = true;
        return false;
    }
    return true;
}

struct FormatGuard {
    AVFormatContext *ctx{};
    ~FormatGuard() {
        if (ctx)
            avformat_close_input(&ctx);
    }
};

struct CodecGuard {
    AVCodecContext *ctx{};
    ~CodecGuard() {
        if (ctx)
            avcodec_free_context(&ctx);
    }
};

struct FrameGuard {
    AVFrame *frame{};
    ~FrameGuard() {
        if (frame)
            av_frame_free(&frame);
    }
};

struct PacketGuard {
    AVPacket *pkt{};
    ~PacketGuard() {
        if (pkt)
            av_packet_free(&pkt);
    }
};

struct SwsGuard {
    SwsContext *ctx{};
    ~SwsGuard() {
        if (ctx)
            sws_freeContext(ctx);
    }
};

struct SwrGuard {
    SwrContext *ctx{};
    ~SwrGuard() {
        if (ctx)
            swr_free(&ctx);
    }
};

struct PcmGuard {
    PcmHandle handle;
    ~PcmGuard() {
        if (handle)
            pcm_close(handle);
    }
};

} // namespace

namespace gex {

void ffmpeg_cancel_video() {
    g_cancel_video.store(true, std::memory_order_relaxed);
}

bool ffmpeg_play_video(VideoWindow *window, const char *path, volatile int32_t *completion) {
    if (!window || !path)
        return false;

    const std::string resolved = resolve_video_path(path);
    if (resolved.empty()) {
        std::error_code ec;
        const std::string cwd = std::filesystem::current_path(ec).string();
        log_fmv_error("GEX FMV file not found (cwd)", cwd.c_str());
        log_fmv_error("GEX FMV file not found", path);
        return false;
    }
    log_fmv_info("GEX FMV opening", resolved.c_str());

    FormatGuard fmt;
    int err = avformat_open_input(&fmt.ctx, resolved.c_str(), nullptr, nullptr);
    if (err < 0) {
        log_fmv_error("GEX FMV failed to open", resolved.c_str(), err);
        return false;
    }
    err = avformat_find_stream_info(fmt.ctx, nullptr);
    if (err < 0) {
        log_fmv_error("GEX FMV failed to read stream info", resolved.c_str(), err);
        return false;
    }

    const int video_index = av_find_best_stream(fmt.ctx, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (video_index < 0) {
        log_fmv_error("GEX FMV has no video stream", resolved.c_str(), video_index);
        return false;
    }
    const int audio_index = av_find_best_stream(fmt.ctx, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);

    AVStream *video_stream = fmt.ctx->streams[video_index];
    const AVCodec *video_codec = avcodec_find_decoder(video_stream->codecpar->codec_id);
    if (!video_codec) {
        log_fmv_error("GEX FMV unsupported video codec", resolved.c_str());
        return false;
    }

    CodecGuard video_ctx{avcodec_alloc_context3(video_codec)};
    if (!video_ctx.ctx || (err = avcodec_parameters_to_context(video_ctx.ctx, video_stream->codecpar)) < 0 ||
        (err = avcodec_open2(video_ctx.ctx, video_codec, nullptr)) < 0) {
        log_fmv_error("GEX FMV failed to initialize video decoder", resolved.c_str(), err);
        return false;
    }

    CodecGuard audio_ctx;
    SwrGuard swr;
    AudioRingBuffer audio_ring;
    PcmGuard pcm;

    if (audio_index >= 0) {
        AVStream *audio_stream = fmt.ctx->streams[audio_index];
        const AVCodec *audio_codec = avcodec_find_decoder(audio_stream->codecpar->codec_id);
        if (audio_codec) {
            audio_ctx.ctx = avcodec_alloc_context3(audio_codec);
            if (audio_ctx.ctx && avcodec_parameters_to_context(audio_ctx.ctx, audio_stream->codecpar) >= 0 &&
                avcodec_open2(audio_ctx.ctx, audio_codec, nullptr) >= 0) {
                AVChannelLayout out_layout{};
                av_channel_layout_default(&out_layout, 2);
                AVChannelLayout in_layout{};
                if (audio_ctx.ctx->ch_layout.nb_channels > 0)
                    av_channel_layout_copy(&in_layout, &audio_ctx.ctx->ch_layout);
                else
                    av_channel_layout_default(&in_layout, 1);

                if (swr_alloc_set_opts2(&swr.ctx, &out_layout, AV_SAMPLE_FMT_S16,
                                        static_cast<int>(pcm_output_rate), &in_layout, audio_ctx.ctx->sample_fmt,
                                        audio_ctx.ctx->sample_rate, 0, nullptr) >= 0 &&
                    swr_init(swr.ctx) >= 0) {
                    pcm.handle = pcm_open(&AudioRingBuffer::mix_callback, &audio_ring);
                }
                av_channel_layout_uninit(&in_layout);
                av_channel_layout_uninit(&out_layout);
            }
        }
    }

    PacketGuard packet{av_packet_alloc()};
    FrameGuard video_frame{av_frame_alloc()};
    FrameGuard audio_frame{av_frame_alloc()};
    if (!packet.pkt || !video_frame.frame || !audio_frame.frame)
        return false;

    SwsGuard sws;
    int sws_width = 0;
    int sws_height = 0;
    AVPixelFormat sws_fmt = AV_PIX_FMT_NONE;
    std::vector<std::uint32_t> rgb_buffer;
    std::vector<std::uint8_t> resample_buffer;

    double fps = av_q2d(video_stream->avg_frame_rate);
    if (fps <= 0.0)
        fps = av_q2d(video_stream->r_frame_rate);
    if (fps <= 0.0)
        fps = 15.0;
    const double video_tb = av_q2d(video_stream->time_base);

    g_cancel_video.store(false, std::memory_order_relaxed);
    if (!window->pump()) {
        gGameMainLoopState = 2;
        if (completion)
            *completion = 1;
        return true;
    }
    bool skip_was_held = is_skip_input_pressed(window);
    bool stopped_by_user = false;
    bool present_failed = false;

    bool clock_started = false;
    double first_pts = 0.0;
    std::uint64_t frame_index = 0;
    auto start_time = std::chrono::steady_clock::now();

    auto decode_audio_frames = [&]() {
        if (!audio_ctx.ctx || !swr.ctx || !pcm.handle)
            return;
        while (avcodec_receive_frame(audio_ctx.ctx, audio_frame.frame) == 0) {
            const int max_out_samples =
                swr_get_out_samples(swr.ctx, audio_frame.frame->nb_samples) + 64;
            if (max_out_samples <= 0)
                continue;
            const std::size_t needed_bytes = static_cast<std::size_t>(max_out_samples) * 2u * sizeof(std::int16_t);
            if (resample_buffer.size() < needed_bytes)
                resample_buffer.resize(needed_bytes);
            std::uint8_t *out_planes[1] = {resample_buffer.data()};
            const int converted =
                swr_convert(swr.ctx, out_planes, max_out_samples,
                            const_cast<const std::uint8_t **>(audio_frame.frame->extended_data),
                            audio_frame.frame->nb_samples);
            if (converted > 0) {
                audio_ring.push(resample_buffer.data(),
                                static_cast<std::size_t>(converted) * 2u * sizeof(std::int16_t));
            }
            av_frame_unref(audio_frame.frame);
        }
    };

    auto present_video_frames = [&]() -> bool {
        while (avcodec_receive_frame(video_ctx.ctx, video_frame.frame) == 0) {
            const int w = video_frame.frame->width;
            const int h = video_frame.frame->height;
            const auto pix_fmt = static_cast<AVPixelFormat>(video_frame.frame->format);
            if (w <= 0 || h <= 0) {
                av_frame_unref(video_frame.frame);
                continue;
            }
            if (!sws.ctx || sws_width != w || sws_height != h || sws_fmt != pix_fmt) {
                if (sws.ctx)
                    sws_freeContext(sws.ctx);
                sws.ctx = sws_getContext(w, h, pix_fmt, w, h, AV_PIX_FMT_RGB32, SWS_POINT, nullptr, nullptr, nullptr);
                sws_width = w;
                sws_height = h;
                sws_fmt = pix_fmt;
                rgb_buffer.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0xff000000u);
            }
            if (!sws.ctx) {
                log_fmv_error("GEX FMV sws_getContext failed", resolved.c_str());
                av_frame_unref(video_frame.frame);
                return false;
            }

            std::uint8_t *dst_planes[4] = {reinterpret_cast<std::uint8_t *>(rgb_buffer.data()), nullptr, nullptr,
                                           nullptr};
            int dst_linesize[4] = {w * static_cast<int>(sizeof(std::uint32_t)), 0, 0, 0};
            sws_scale(sws.ctx, video_frame.frame->data, video_frame.frame->linesize, 0, h, dst_planes, dst_linesize);

            double pts_sec = static_cast<double>(frame_index) / fps;
            if (video_frame.frame->best_effort_timestamp != AV_NOPTS_VALUE && video_tb > 0.0)
                pts_sec = static_cast<double>(video_frame.frame->best_effort_timestamp) * video_tb;

            if (!clock_started) {
                clock_started = true;
                first_pts = pts_sec;
                start_time = std::chrono::steady_clock::now();
            }
            const double target_sec = std::max(0.0, pts_sec - first_pts);
            ++frame_index;
            av_frame_unref(video_frame.frame);

            bool yielded = false;
            for (;;) {
                if (!poll_playback_control(window, skip_was_held, stopped_by_user))
                    return false;
                const double elapsed =
                    std::chrono::duration<double>(std::chrono::steady_clock::now() - start_time).count();
                const double remaining = target_sec - elapsed;
                if (remaining <= 0.001)
                    break;
                const auto sleep_ms = std::min<int>(5, std::max<int>(1, static_cast<int>(remaining * 1000.0)));
                sleep_playback_ms(sleep_ms);
                yielded = true;
            }

            if (!window->present_rgb({rgb_buffer.data(), w * static_cast<int>(sizeof(std::uint32_t)), w, h})) {
                log_fmv_error("GEX FMV present_rgb failed", resolved.c_str());
                present_failed = true;
                return false;
            }
#ifdef __EMSCRIPTEN__
            if (!yielded)
                gex_sleep(0);
#else
            (void)yielded;
#endif
        }
        return true;
    };

    while (!stopped_by_user && !present_failed) {
        if (!poll_playback_control(window, skip_was_held, stopped_by_user))
            break;

        const int read_err = av_read_frame(fmt.ctx, packet.pkt);
        if (read_err < 0)
            break;

        if (packet.pkt->stream_index == video_index) {
            if (avcodec_send_packet(video_ctx.ctx, packet.pkt) >= 0) {
                if (!present_video_frames()) {
                    av_packet_unref(packet.pkt);
                    break;
                }
            }
        } else if (audio_index >= 0 && packet.pkt->stream_index == audio_index && audio_ctx.ctx) {
            if (avcodec_send_packet(audio_ctx.ctx, packet.pkt) >= 0)
                decode_audio_frames();
        }
        av_packet_unref(packet.pkt);
    }

    if (!stopped_by_user && !present_failed) {
        avcodec_send_packet(video_ctx.ctx, nullptr);
        present_video_frames();
        if (audio_ctx.ctx && swr.ctx && pcm.handle) {
            avcodec_send_packet(audio_ctx.ctx, nullptr);
            decode_audio_frames();
            const auto drain_deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(250);
            while (audio_ring.queued_bytes() > 0 && std::chrono::steady_clock::now() < drain_deadline) {
                if (!poll_playback_control(window, skip_was_held, stopped_by_user))
                    break;
                sleep_playback_ms(5);
            }
        }
    }

    // Drain any queued skip characters so they don't immediately activate title menu options.
    while (window->keyboard().take_character() != 0) {}

    if (completion)
        *completion = 1;
    return true;
}

} // namespace gex
