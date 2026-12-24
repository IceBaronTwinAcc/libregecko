#include "dc_platform.h"
#include "audio_gain.h"
#include "spu_transfer.h"

#include "gex/game/settings.h"
#include "gex/platform/video.h"

#include <arch/cache.h>
#include <arch/timer.h>
#include <dc/maple.h>
#include <dc/maple/controller.h>
#include <dc/pvr.h>
#include <dc/sound/stream.h>
#include <dc/spu.h>
#include <dc/sq.h>
#include <kos/dbgio.h>
#include <kos/fs.h>
#include <kos/thread.h>

extern "C" {
#include <inttypes.h>
#include "mpeg2.h"
}

#include <malloc.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr int kTexWidth = 512;
constexpr int kTexHeight = 256;
constexpr float kScreenW = 320.0f;
constexpr float kScreenH = 240.0f;
constexpr int kAudioSampleRate = 22050;
constexpr std::uint64_t kFrameUs = 66667u; // Exact 15.000 fps (4 vsyncs @ 60 Hz)
constexpr std::size_t kAudioBufBytes = 32768u; // 32 KB per channel (~743 ms total, ~371 ms per half-buffer)
constexpr std::uint64_t kAudioPollIntervalUs = 10000u; // Poll AICA playhead at 100 Hz (avoids G2 bus hammering)
constexpr std::size_t kRingChunkBytes = 32768u; // Multiple of 2048 & 32 for multi-sector GD-ROM DMA
constexpr std::size_t kRingChunkCount = 8u;     // 256 KB async read-ahead ring buffer

struct AsyncFileRing {
    file_t fd{FILEHND_INVALID};
    alignas(32) std::uint8_t chunks[kRingChunkCount][kRingChunkBytes]{};
    std::size_t chunk_len[kRingChunkCount]{};
    std::atomic<unsigned> head{0}; // Consumer reads head % kRingChunkCount
    std::atomic<unsigned> tail{0}; // Producer writes tail % kRingChunkCount
    std::atomic<bool> eof{false};
    std::atomic<bool> stop{false};
};

void *async_reader_thread(void *arg) {
    auto *ring = reinterpret_cast<AsyncFileRing *>(arg);
    while (!ring->stop.load(std::memory_order_relaxed)) {
        const unsigned t = ring->tail.load(std::memory_order_relaxed);
        const unsigned h = ring->head.load(std::memory_order_acquire);
        if ((t - h) >= kRingChunkCount) {
            thd_sleep(5);
            continue;
        }
        const unsigned slot = t & (kRingChunkCount - 1u);
        const ssize_t got = fs_read(ring->fd, ring->chunks[slot], kRingChunkBytes);
        if (got <= 0) {
            ring->eof.store(true, std::memory_order_release);
            break;
        }
        ring->chunk_len[slot] = static_cast<std::size_t>(got);
        ring->tail.store(t + 1u, std::memory_order_release);
    }
    return nullptr;
}

std::string resolve_media_path(const char *raw_path, const char *new_ext) {
    if (!raw_path)
        return {};
    std::string p(raw_path);
    for (char &ch : p) {
        if (ch == '\\')
            ch = '/';
        else
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    while (!p.empty() && p.front() == '/')
        p.erase(p.begin());
    if (p.size() >= 4 && p.compare(p.size() - 4, 4, ".AVI") == 0)
        p.replace(p.size() - 4, 4, new_ext);
    if (p.rfind("CD/", 0) == 0)
        return "/" + p;
    return "/cd/" + p;
}

std::uint32_t read_controller_buttons() {
    maple_device_t *dev = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    if (!dev)
        return 0;
    auto *st = reinterpret_cast<cont_state_t *>(maple_dev_status(dev));
    return st ? st->buttons : 0u;
}

struct PcmTrack {
    std::unique_ptr<std::uint8_t, decltype(&std::free)> data{nullptr, std::free};
    std::size_t size{0};
};

struct PcmStreamState {
    PcmTrack left;
    PcmTrack right;
    std::size_t pos{0};
};

PcmTrack load_pcm_track(const std::string &path, std::size_t expected_size = 0) {
    const file_t fd = fs_open(path.c_str(), O_RDONLY);
    if (fd == FILEHND_INVALID)
        return {};

    const ssize_t file_size = fs_total(fd);
    if (file_size <= 0 || file_size % 2 != 0 ||
        (expected_size != 0 && static_cast<std::size_t>(file_size) != expected_size)) {
        dbgio_printf("[GEX DC FMV] Invalid PCM size for %s\n", path.c_str());
        fs_close(fd);
        return {};
    }

    // Preload in GD-ROM DMA chunks so only the video needs disc I/O during playback.
    PcmTrack track;
    track.size = static_cast<std::size_t>(file_size);
    const std::size_t alloc_size = (track.size + kAudioBufBytes + 31u) & ~std::size_t{31u};
    track.data.reset(static_cast<std::uint8_t *>(memalign(32u, alloc_size)));
    if (!track.data) {
        dbgio_printf("[GEX DC FMV] Out of memory loading %s\n", path.c_str());
        fs_close(fd);
        return {};
    }

    constexpr std::size_t kPcmDmaChunk = 131072u;
    std::size_t off = 0;
    while (off < track.size) {
        const std::size_t want = std::min(kPcmDmaChunk, track.size - off);
        const ssize_t got = fs_read(fd, track.data.get() + off, want);
        if (got <= 0)
            break;
        off += static_cast<std::size_t>(got);
    }
    fs_close(fd);
    if (off != track.size) {
        dbgio_printf("[GEX DC FMV] Short read loading %s\n", path.c_str());
        return {};
    }
    std::memset(track.data.get() + off, 0, alloc_size - off);
    return track;
}

// Direct synchronous FIFO-paced G2 PIO transfer to AICA SPU RAM (bypasses KOS's async G2
// spu_dma_transfer path and avoids SQ-to-G2 FIFO overruns / Store Queue contention during YUV uploads).
std::size_t pcm_direct_callback(snd_stream_hnd_t hnd, uintptr_t left, uintptr_t right, std::size_t size_req) {
    auto *st = reinterpret_cast<PcmStreamState *>(snd_stream_get_userdata(hnd));
    if (!st || size_req == 0)
        return 0;
    // KOS passes and advances by the total byte count even for direct, planar transfers.
    const std::size_t channels = st->right.data ? 2u : 1u;
    const std::size_t want = std::min(size_req / channels, kAudioBufBytes / 2u) & ~std::size_t{3u};
    if (want == 0)
        return 0;
    const auto upload = [&](const PcmTrack &track, uintptr_t addr) {
        const uintptr_t dst = addr - SPU_RAM_UNCACHED_BASE;
        if (st->pos < track.size)
            dc_spu_memload(dst, track.data.get() + st->pos, want);
        else
            dc_spu_memset(dst, 0, want);
    };
    upload(st->left, left);
    if (st->right.data)
        upload(st->right, right);
    st->pos = std::min(st->pos + want, st->left.size);
    return want * channels;
}

void upload_yuv420_hw(pvr_ptr_t tex_vram, const std::uint8_t *y_plane, const std::uint8_t *u_plane,
                      const std::uint8_t *v_plane, unsigned int width, unsigned int height, unsigned int y_stride,
                      unsigned int c_stride) {
    const unsigned int fw = std::min(width, static_cast<unsigned int>(kTexWidth)) & ~15u;
    const unsigned int fh = std::min(height, static_cast<unsigned int>(kTexHeight)) & ~15u;
    if (fw == 0 || fh == 0)
        return;

    PVR_SET(PVR_YUV_ADDR, reinterpret_cast<std::uintptr_t>(tex_vram) & 0x00ffffffu);
    PVR_SET(PVR_YUV_CFG, (0x00u << 24) | (((fh >> 4) - 1u) << 8) | ((static_cast<unsigned int>(kTexWidth) >> 4) - 1u));
    (void)PVR_GET(PVR_YUV_CFG);

    const std::size_t dummies = (384u * ((static_cast<unsigned int>(kTexWidth) >> 4) - (fw >> 4))) >> 5;
    auto *sq_base = reinterpret_cast<std::uint8_t *>(SQ_MASK_DEST_ADDR(PVR_TA_YUV_CONV));
    auto *sq_u = sq_base;
    auto *sq_v = sq_base + 64;
    auto *sq_y = sq_base + 128;
    auto *sq_zero = reinterpret_cast<volatile std::uint32_t *>(sq_base);

    sq_lock(reinterpret_cast<void *>(PVR_TA_YUV_CONV));

    for (unsigned int y_blk = 0; y_blk < fh; y_blk += 16u) {
        for (unsigned int x_blk = 0; x_blk < fw; x_blk += 16u) {
            const unsigned int c_off_base = (y_blk >> 1) * c_stride + (x_blk >> 1);
            for (unsigned int i = 0; i < 8u; ++i) {
                const auto *src = reinterpret_cast<const std::uint32_t *>(u_plane + c_off_base + i * c_stride);
                auto *dst = reinterpret_cast<std::uint32_t *>(sq_u + i * 8u);
                dst[0] = src[0];
                dst[1] = src[1];
                if (((i + 1u) & 3u) == 0u)
                    sq_flush(dst);
            }
            for (unsigned int i = 0; i < 8u; ++i) {
                const auto *src = reinterpret_cast<const std::uint32_t *>(v_plane + c_off_base + i * c_stride);
                auto *dst = reinterpret_cast<std::uint32_t *>(sq_v + i * 8u);
                dst[0] = src[0];
                dst[1] = src[1];
                if (((i + 1u) & 3u) == 0u)
                    sq_flush(dst);
            }
            for (unsigned int b = 0; b < 4u; ++b) {
                const unsigned int by = y_blk + ((b >> 1) << 3);
                const unsigned int bx = x_blk + ((b & 1u) << 3);
                const unsigned int y_off_base = by * y_stride + bx;
                std::uint8_t *dst_blk = sq_y + b * 64u;
                for (unsigned int j = 0; j < 8u; ++j) {
                    const auto *src = reinterpret_cast<const std::uint32_t *>(y_plane + y_off_base + j * y_stride);
                    auto *dst = reinterpret_cast<std::uint32_t *>(dst_blk + j * 8u);
                    dst[0] = src[0];
                    dst[1] = src[1];
                    if (((j + 1u) & 3u) == 0u)
                        sq_flush(dst);
                }
            }
        }
        if (dummies > 0) {
            sq_zero[0] = 0u;
            sq_zero[1] = 0u;
            sq_zero[2] = 0u;
            sq_zero[3] = 0u;
            sq_zero[4] = 0u;
            sq_zero[5] = 0u;
            sq_zero[6] = 0u;
            sq_zero[7] = 0u;
            for (std::size_t d = 0; d < dummies; ++d)
                sq_flush(const_cast<std::uint32_t *>(sq_zero));
        }
    }

    sq_wait();
    sq_unlock();
}

void draw_video_quad(const pvr_poly_hdr_t &hdr, float u_max, float v_max) {
    const GexSettings *settings = gex_settings_get();
    const bool anamorphic_16_9 = settings && settings->aspect_ratio == GEX_ASPECT_16_9;
    // In 16:9 anamorphic mode, pillarbox 4:3 FMVs (320 * 320 / 400 = 256px centered)
    // so the 16:9 display stretches them back to true 4:3 instead of widescreen.
    const float x0 = anamorphic_16_9 ? 32.0f : 0.0f;
    const float x1 = anamorphic_16_9 ? (kScreenW - 32.0f) : kScreenW;

    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);

    pvr_dr_state_t dr;
    pvr_dr_init(&dr);
    if (anamorphic_16_9) {
        pvr_poly_cxt_t bg_cxt;
        pvr_poly_hdr_t bg_hdr;
        pvr_poly_cxt_col(&bg_cxt, PVR_LIST_OP_POLY);
        bg_cxt.gen.culling = PVR_CULLING_NONE;
        bg_cxt.gen.shading = PVR_SHADE_FLAT;
        pvr_poly_compile(&bg_hdr, &bg_cxt);
        auto *bph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *bph = bg_hdr;
        pvr_dr_commit(bph);
        const float bxs[4] = {0.0f, kScreenW, 0.0f, kScreenW};
        const float bys[4] = {0.0f, 0.0f, kScreenH, kScreenH};
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = bxs[i];
            v->y = bys[i];
            v->z = 0.25f;
            v->u = 0.0f;
            v->v = 0.0f;
            v->argb = 0xFF000000u;
            v->oargb = 0u;
            pvr_dr_commit(v);
        }
    }

    auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
    *ph = hdr;
    pvr_dr_commit(ph);

    const float xs[4] = {x0, x1, x0, x1};
    const float ys[4] = {0.0f, 0.0f, kScreenH, kScreenH};
    const float us[4] = {0.0f, u_max, 0.0f, u_max};
    const float vs[4] = {0.0f, 0.0f, v_max, v_max};

    for (int i = 0; i < 4; ++i) {
        auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
        v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        v->x = xs[i];
        v->y = ys[i];
        v->z = 1.0f;
        v->u = us[i];
        v->v = vs[i];
        v->argb = 0xFFFFFFFFu;
        v->oargb = 0u;
        pvr_dr_commit(v);
    }
    pvr_dr_finish();

    pvr_list_finish();
    pvr_scene_finish();
}

void draw_black_frame() {
    pvr_poly_cxt_t cxt;
    pvr_poly_hdr_t hdr;
    pvr_poly_cxt_col(&cxt, PVR_LIST_OP_POLY);
    cxt.gen.culling = PVR_CULLING_NONE;
    cxt.gen.shading = PVR_SHADE_FLAT;
    pvr_poly_compile(&hdr, &cxt);

    pvr_wait_ready();
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);

    pvr_dr_state_t dr;
    pvr_dr_init(&dr);
    auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
    *ph = hdr;
    pvr_dr_commit(ph);

    const float xs[4] = {0.0f, kScreenW, 0.0f, kScreenW};
    const float ys[4] = {0.0f, 0.0f, kScreenH, kScreenH};
    for (int i = 0; i < 4; ++i) {
        auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
        v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        v->x = xs[i];
        v->y = ys[i];
        v->z = 0.25f;
        v->u = 0.0f;
        v->v = 0.0f;
        v->argb = 0xFF000000u;
        v->oargb = 0u;
        pvr_dr_commit(v);
    }
    pvr_dr_finish();

    pvr_list_finish();
    pvr_scene_finish();
}

class DreamcastVideoWindow final : public gex::VideoWindow {
  public:
    bool pump() override {
        return true;
    }

    bool present(gex::FrameView /*frame*/) override {
        // Rendered directly by DreamcastPvrRenderer via gex::bind_renderer().
        return true;
    }
};

class DreamcastVideoPlayer final : public gex::VideoPlayerBackend {
  public:
    bool play(const char *path, volatile int32_t *completion) override {
        cancelled_.store(false, std::memory_order_relaxed);
        draw_black_frame();
        const std::string m1v_path = resolve_media_path(path, ".M1V");
        const std::string pcm_path = resolve_media_path(path, ".PCM");
        dbgio_printf("[GEX DC FMV] Opening %s\n", m1v_path.c_str());

        file_t vfd = fs_open(m1v_path.c_str(), O_RDONLY);
        if (vfd == FILEHND_INVALID) {
            dbgio_printf("[GEX DC FMV] Failed to open %s\n", m1v_path.c_str());
            if (completion)
                *completion = 1;
            return false;
        }

        PcmStreamState audio;
        snd_stream_hnd_t shnd = SND_STREAM_INVALID;
        audio.left = load_pcm_track(pcm_path);
        if (audio.left.data) {
            audio.right = load_pcm_track(resolve_media_path(path, ".PCR"), audio.left.size);
            shnd = snd_stream_alloc(nullptr, static_cast<int>(kAudioBufBytes));
            if (shnd != SND_STREAM_INVALID) {
                snd_stream_set_callback_direct(shnd, pcm_direct_callback);
                snd_stream_set_userdata(shnd, &audio);
            } else {
                dbgio_printf("[GEX DC FMV] Could not allocate PCM stream for %s\n", pcm_path.c_str());
            }
        }
        const int audio_channels = shnd == SND_STREAM_INVALID ? 0 : (audio.right.data ? 2 : 1);

        mpeg2_accel(0);
        mpeg2dec_t *dec = mpeg2_init();
        if (!dec) {
            if (shnd != SND_STREAM_INVALID)
                snd_stream_destroy(shnd);
            fs_close(vfd);
            if (completion)
                *completion = 1;
            return false;
        }
        const mpeg2_info_t *info = mpeg2_info(dec);

        pvr_ptr_t tex_vram[2]{
            pvr_mem_malloc(static_cast<std::size_t>(kTexWidth) * kTexHeight * 2u),
            pvr_mem_malloc(static_cast<std::size_t>(kTexWidth) * kTexHeight * 2u),
        };
        if (!tex_vram[0] || !tex_vram[1]) {
            dbgio_printf("[GEX DC FMV] pvr_mem_malloc failed\n");
            if (tex_vram[0])
                pvr_mem_free(tex_vram[0]);
            if (tex_vram[1])
                pvr_mem_free(tex_vram[1]);
            if (shnd != SND_STREAM_INVALID)
                snd_stream_destroy(shnd);
            mpeg2_close(dec);
            fs_close(vfd);
            if (completion)
                *completion = 1;
            return false;
        }

        pvr_poly_hdr_t hdr[2];
        for (int i = 0; i < 2; ++i) {
            pvr_poly_cxt_t cxt;
            pvr_poly_cxt_txr(&cxt, PVR_LIST_OP_POLY, PVR_TXRFMT_YUV422 | PVR_TXRFMT_NONTWIDDLED, kTexWidth, kTexHeight,
                             tex_vram[i], PVR_FILTER_NONE);
            cxt.gen.culling = PVR_CULLING_NONE;
            cxt.gen.shading = PVR_SHADE_FLAT;
            cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
            pvr_poly_compile(&hdr[i], &cxt);
        }

        // Start async DMA reader thread and pre-buffer 64 KB before frame 0.
        auto ring = std::make_unique<AsyncFileRing>();
        ring->fd = vfd;
        kthread_t *reader_thd = thd_create(0, async_reader_thread, ring.get());
        if (!reader_thd) {
            ring->eof.store(true, std::memory_order_release);
        } else {
            while ((ring->tail.load(std::memory_order_acquire) < 2u) && !ring->eof.load(std::memory_order_acquire))
                thd_sleep(2);
        }

        constexpr std::uint32_t kSkipMask = CONT_START | CONT_A | CONT_B;
        std::uint32_t prev_buttons = read_controller_buttons();
        unsigned prev_keys = gex::dc::poll_keyboard_movie_keys();
        bool audio_started = false;
        std::uint64_t last_audio_poll_us = 0;
        auto maybe_poll_audio = [&]() {
            if (shnd == SND_STREAM_INVALID || !audio_started)
                return;
            const std::uint64_t now = timer_us_gettime64();
            if (now - last_audio_poll_us >= kAudioPollIntervalUs) {
                snd_stream_poll(shnd);
                last_audio_poll_us = now;
            }
        };
        std::uint64_t start_us = 0;
        std::uint64_t frame_idx = 0;
        std::uint64_t work_t0 = timer_us_gettime64();
        std::uint64_t max_work_us = 0;
        unsigned slow_frames = 0;
        int cur_buf = 0;
        unsigned int vid_w = 320u;
        unsigned int vid_h = 240u;
        float u_max = 320.0f / static_cast<float>(kTexWidth);
        float v_max = 240.0f / static_cast<float>(kTexHeight);
        bool holding_slot = false;

        while (!cancelled_.load(std::memory_order_relaxed)) {
            const mpeg2_state_t state = mpeg2_parse(dec);
            if (state == STATE_BUFFER) {
                if (holding_slot) {
                    ring->head.store(ring->head.load(std::memory_order_relaxed) + 1u, std::memory_order_release);
                    holding_slot = false;
                }
                while (ring->head.load(std::memory_order_relaxed) == ring->tail.load(std::memory_order_acquire)) {
                    if (ring->eof.load(std::memory_order_acquire))
                        break;
                    maybe_poll_audio();
                    thd_sleep(2);
                }
                const unsigned h = ring->head.load(std::memory_order_relaxed);
                if (h == ring->tail.load(std::memory_order_acquire))
                    break;
                const unsigned slot = h & (kRingChunkCount - 1u);
                const std::size_t n = ring->chunk_len[slot];
                mpeg2_buffer(dec, ring->chunks[slot], ring->chunks[slot] + n);
                holding_slot = true;
            } else if (state == STATE_SEQUENCE) {
                if (info->sequence) {
                    vid_w = info->sequence->width;
                    vid_h = info->sequence->height;
                    u_max = static_cast<float>(std::min(vid_w, static_cast<unsigned int>(kTexWidth))) /
                            static_cast<float>(kTexWidth);
                    v_max = static_cast<float>(std::min(vid_h, static_cast<unsigned int>(kTexHeight))) /
                            static_cast<float>(kTexHeight);
                    dbgio_printf("[GEX DC FMV] Playing %ux%u @ 15fps (libmpeg2) audio=%d\n", vid_w, vid_h,
                                 audio_channels);
                }
            } else if ((state == STATE_SLICE || state == STATE_END || state == STATE_INVALID_END) &&
                       info->display_fbuf && info->sequence) {
                if (!audio_started) {
                    audio_started = true;
                    if (shnd != SND_STREAM_INVALID) {
                        const GexSettings *settings = gex_settings_get();
                        const int master_pct = settings ? settings->master_volume : 100;
                        snd_stream_start(shnd, kAudioSampleRate, audio_channels == 2);
                        snd_stream_volume(shnd, gex::dc::voice_volume(gex::dc::music_voice_gain, master_pct));
                    }
                    start_us = timer_us_gettime64();
                    last_audio_poll_us = start_us;
                    work_t0 = start_us;
                }
                maybe_poll_audio();

                // Ensure the PowerVR2 TA is idle before programming PVR_YUV_ADDR/CFG and bursting to PVR_TA_YUV_CONV.
                pvr_wait_ready();
                upload_yuv420_hw(tex_vram[cur_buf], info->display_fbuf->buf[0], info->display_fbuf->buf[1],
                                 info->display_fbuf->buf[2], vid_w, vid_h, info->sequence->width,
                                 info->sequence->chroma_width);
                const std::uint64_t work_us = timer_us_gettime64() - work_t0;
                if (work_us > max_work_us)
                    max_work_us = work_us;
                if (work_us > kFrameUs)
                    ++slow_frames;

                draw_video_quad(hdr[cur_buf], u_max, v_max);
                cur_buf ^= 1;
                ++frame_idx;

                const std::uint64_t target_us = start_us + frame_idx * kFrameUs;
                for (;;) {
                    maybe_poll_audio();
                    const std::uint32_t b = read_controller_buttons();
                    const std::uint32_t p = b & ~prev_buttons;
                    prev_buttons = b;
                    const unsigned keys = gex::dc::poll_keyboard_movie_keys();
                    const unsigned pressed_keys = keys & ~prev_keys;
                    prev_keys = keys;
                    if ((p & kSkipMask) || pressed_keys) {
                        cancelled_.store(true, std::memory_order_relaxed);
                        break;
                    }
                    const std::uint64_t now = timer_us_gettime64();
                    if (now >= target_us)
                        break;
                    if (target_us > now + 3000u)
                        thd_sleep(2);
                    else
                        thd_pass();
                }
                work_t0 = timer_us_gettime64();
            }
        }

        ring->stop.store(true, std::memory_order_release);
        if (reader_thd)
            thd_join(reader_thd, nullptr);

        if (shnd != SND_STREAM_INVALID) {
            snd_stream_stop(shnd);
            snd_stream_destroy(shnd);
        }
        draw_black_frame();
        pvr_wait_ready();
        pvr_mem_free(tex_vram[0]);
        pvr_mem_free(tex_vram[1]);
        mpeg2_close(dec);
        fs_close(vfd);

        const unsigned elapsed_ms =
            start_us ? static_cast<unsigned>((timer_us_gettime64() - start_us) / 1000u) : 0u;
        dbgio_printf("[GEX DC FMV] Finished %s (%u frames in %ums, max_work=%ums slow=%u)\n", m1v_path.c_str(),
                     static_cast<unsigned>(frame_idx), elapsed_ms, static_cast<unsigned>(max_work_us / 1000u),
                     slow_frames);
        if (completion)
            *completion = 1;
        return true;
    }

    void cancel() override {
        cancelled_.store(true, std::memory_order_relaxed);
    }

  private:
    std::atomic<bool> cancelled_{false};
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    return std::make_unique<DreamcastVideoWindow>();
}

std::unique_ptr<gex::VideoPlayerBackend> gex::dc::create_video_player() {
    return std::make_unique<DreamcastVideoPlayer>();
}

extern "C" bool gex_platform_show_error_dialog(int /*type*/, const char *text) {
    if (text)
        dbgio_printf("[GEX DC ERROR] %s\n", text);
    return false;
}
