#include "pcm_output.h"
#include "pcm_output_state.h"
#ifdef __EMSCRIPTEN__
#include "gex/platform/timer.h"
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

namespace {
std::atomic<int> g_master_volume_pct{100};
} // namespace

struct AudioBuffer;
struct AudioDevice {
    PcmHandle output;
    AudioBuffer *buffers{};
    unsigned references{1};
};

struct AudioBuffer {
    AudioDevice *device;
    AudioBuffer *next;
    std::unique_ptr<unsigned char[]> pcm;
    unsigned size;
    unsigned rate;
    unsigned cursor{}, remainder{};
    int32_t level{}, balance{};
    int left_gain{256}, right_gain{256};
    bool playing{}, loop{};
#ifdef __EMSCRIPTEN__
    uint32_t web_end_ms{0};
#endif
};

void PcmOutput::render(std::uint8_t *stream, std::size_t length) {
    std::unique_lock<std::mutex> guard(mutex);
    changed.wait(guard, [this] { return closed || !locked; });
    if (closed)
        std::memset(stream, 0, length);
    else
        mix(context, stream, length);
}

void PcmOutput::close() {
    std::call_once(closing, [this] {
        {
            std::lock_guard<std::mutex> guard(mutex);
            closed = true;
        }
        changed.notify_all();
        const std::lock_guard<std::mutex> backend_guard(backend_mutex);
        stop_backend();
    });
}

void PcmOutput::lock() {
    std::unique_lock<std::mutex> guard(mutex);
    changed.wait(guard, [this] { return !locked; });
    locked = true;
}

void PcmOutput::unlock() {
    {
        std::lock_guard<std::mutex> guard(mutex);
        locked = false;
    }
    changed.notify_all();
    update_activity();
}

void PcmOutput::update_activity() {
    const std::lock_guard<std::mutex> backend_guard(backend_mutex);
    bool next;
    {
        const std::lock_guard<std::mutex> guard(mutex);
        if (closed || backend_active == requested_active)
            return;
        next = requested_active;
        backend_active = next;
    }
    set_backend_active(next);
}

void PcmOutput::request_active(bool active) {
    const std::lock_guard<std::mutex> guard(mutex);
    requested_active = active;
}

void PcmOutput::set_activity_callback(bool (*callback)(void *)) {
    const std::lock_guard<std::mutex> guard(mutex);
    activity = callback;
}

void PcmOutput::refresh_activity() {
    {
        const std::lock_guard<std::mutex> guard(mutex);
        if (closed || locked || !activity)
            return;
        requested_active = activity(context);
    }
    update_activity();
}

void pcm_close(const PcmHandle &output) {
    if (output)
        output->close();
}

void pcm_lock(const PcmHandle &output) {
    output->lock();
}

void pcm_unlock(const PcmHandle &output) {
    output->unlock();
}
void pcm_set_active(const PcmHandle &output, bool active) {
    output->request_active(active);
}

namespace {

constexpr int invalid_parameter = -1;
constexpr int out_of_memory = -2;
constexpr int no_driver = -3;

struct AudioLock {
    explicit AudioLock(const AudioDevice *device) : output(device->output), device(device) {
        pcm_lock(output);
    }
    ~AudioLock() {
        bool active = false;
        for (auto *buffer = device->buffers; buffer; buffer = buffer->next)
            active |= buffer->playing;
        pcm_set_active(output, active);
        pcm_unlock(output);
    }
    const PcmHandle output;
    const AudioDevice *device;
    AudioLock(const AudioLock &) = delete;
    AudioLock &operator=(const AudioLock &) = delete;
};

void mix(void *userdata, std::uint8_t *stream, std::size_t length) {
    auto &device = *static_cast<AudioDevice *>(userdata);
    constexpr std::size_t kChunkFrames = 256;
    std::int32_t accum[kChunkFrames * 2];
    int16_t out_chunk[kChunkFrames * 2];
    std::size_t remaining = length / (2 * sizeof(int16_t));

    while (remaining != 0) {
        const std::size_t count = remaining < kChunkFrames ? remaining : kChunkFrames;
        std::memset(accum, 0, count * 2 * sizeof(std::int32_t));

        for (auto *buffer = device.buffers; buffer; buffer = buffer->next) {
            if (!buffer->playing)
                continue;
            const unsigned char *pcm = buffer->pcm.get();
            const unsigned size = buffer->size;
            const unsigned rate = buffer->rate;
            const int left_gain = buffer->left_gain;
            const int right_gain = buffer->right_gain;
            const bool loop = buffer->loop;
            unsigned cursor = buffer->cursor;
            unsigned remainder = buffer->remainder;

            if (rate == pcm_output_rate && remainder == 0) {
                for (std::size_t i = 0; i < count; ++i) {
                    const int sample = int(pcm[cursor]) - 128;
                    accum[i * 2] += sample * left_gain;
                    accum[i * 2 + 1] += sample * right_gain;
                    if (++cursor >= size) {
                        if (loop) {
                            cursor = 0;
                        } else {
                            cursor = 0;
                            buffer->playing = false;
                            break;
                        }
                    }
                }
            } else if (rate * 2u == pcm_output_rate && (remainder == 0 || remainder == rate)) {
                unsigned phase = (remainder != 0) ? 1u : 0u;
                for (std::size_t i = 0; i < count; ++i) {
                    const int sample = int(pcm[cursor]) - 128;
                    accum[i * 2] += sample * left_gain;
                    accum[i * 2 + 1] += sample * right_gain;
                    if (++phase == 2u) {
                        phase = 0u;
                        if (++cursor >= size) {
                            if (loop) {
                                cursor = 0;
                            } else {
                                cursor = 0;
                                phase = 0u;
                                buffer->playing = false;
                                break;
                            }
                        }
                    }
                }
                remainder = phase ? rate : 0u;
            } else {
                for (std::size_t i = 0; i < count; ++i) {
                    const int sample = int(pcm[cursor]) - 128;
                    accum[i * 2] += sample * left_gain;
                    accum[i * 2 + 1] += sample * right_gain;
                    remainder += rate;
                    while (remainder >= pcm_output_rate) {
                        remainder -= pcm_output_rate;
                        ++cursor;
                    }
                    if (cursor >= size) {
                        if (loop) {
                            while (cursor >= size)
                                cursor -= size;
                        } else {
                            cursor = 0;
                            remainder = 0;
                            buffer->playing = false;
                            break;
                        }
                    }
                }
            }
            buffer->cursor = cursor;
            buffer->remainder = remainder;
        }

        const int master_pct = g_master_volume_pct.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < count * 2; ++i) {
            const std::int32_t v =
                (master_pct == 100)
                    ? accum[i]
                    : static_cast<std::int32_t>((static_cast<std::int64_t>(accum[i]) * master_pct) / 100);
            constexpr std::int32_t kKnee = 24576;
            constexpr std::int32_t kHeadroom = 32767 - kKnee;
            if (v > kKnee) {
                const std::int64_t excess = static_cast<std::int64_t>(v) - kKnee;
                out_chunk[i] = static_cast<int16_t>(kKnee + (excess * kHeadroom) / (excess + kHeadroom));
            } else if (v < -kKnee) {
                const std::int64_t excess = -static_cast<std::int64_t>(v) - kKnee;
                out_chunk[i] = static_cast<int16_t>(-(kKnee + (excess * kHeadroom) / (excess + kHeadroom)));
            } else {
                out_chunk[i] = static_cast<int16_t>(v);
            }
        }
        const std::size_t chunk_bytes = count * 2 * sizeof(int16_t);
        std::memcpy(stream, out_chunk, chunk_bytes);
        stream += chunk_bytes;
        remaining -= count;
    }
}

} // namespace

void audio_release(AudioDevice *device) {
    unsigned remaining;
    {
        const AudioLock lock(device);
        remaining = --device->references;
    }
    if (!remaining) {
        pcm_close(device->output);
        delete device;
    }
}

void audio_release(AudioBuffer *buffer) {
    auto *device = buffer->device;
    {
        const AudioLock lock(device);
        auto **next = &device->buffers;
        while (*next != buffer)
            next = &(*next)->next;
        *next = buffer->next;
    }
    delete buffer;
    audio_release(device);
}

int audio_position(AudioBuffer *buffer, uint32_t *play, uint32_t *write) {
    const AudioLock lock(buffer->device);
    if (play)
        *play = buffer->cursor;
    if (write)
        *write = buffer->cursor;
    return 0;
}

int audio_status(AudioBuffer *buffer, uint32_t *status) {
    if (!status)
        return invalid_parameter;
    const AudioLock lock(buffer->device);
    *status = buffer->playing ? (buffer->loop ? audio_playing | audio_looping : audio_playing) : 0;
#ifdef __EMSCRIPTEN__
    if (buffer->playing && !buffer->loop && buffer->web_end_ms != 0 &&
        static_cast<int32_t>(gex_milliseconds() - buffer->web_end_ms) >= 0) {
        buffer->playing = false;
        buffer->cursor = 0;
        buffer->web_end_ms = 0;
        *status = 0;
    }
#endif
    return 0;
}

int audio_map(AudioBuffer *buffer, uint32_t offset, uint32_t bytes, void **first, uint32_t *first_bytes, void **second,
              uint32_t *second_bytes, bool) {
    if (!first || !first_bytes || offset >= buffer->size || bytes > buffer->size || !second || !second_bytes)
        return invalid_parameter;
    pcm_lock(buffer->device->output);
    *first = buffer->pcm.get() + offset;
    *first_bytes = std::min(bytes, buffer->size - offset);
    *second_bytes = bytes - *first_bytes;
    *second = *second_bytes ? buffer->pcm.get() : nullptr;
    return 0;
}

int audio_unmap(AudioBuffer *buffer, void *, uint32_t, void *, uint32_t) {
    pcm_unlock(buffer->device->output);
    return 0;
}

int audio_upload(AudioBuffer *buffer, uint32_t offset, const void *data, uint32_t bytes, bool recover) {
    if (!buffer || (bytes && !data))
        return invalid_parameter;
    if (!bytes)
        return 0;
    void *first = nullptr, *second = nullptr;
    uint32_t first_bytes = 0, second_bytes = 0;
    const auto result = audio_map(buffer, offset, bytes, &first, &first_bytes, &second, &second_bytes, recover);
    if (result != 0)
        return result;
    if (first_bytes)
        std::memcpy(first, data, first_bytes);
    if (second_bytes)
        std::memcpy(second, static_cast<const unsigned char *>(data) + first_bytes, second_bytes);
    return audio_unmap(buffer, first, first_bytes, second, second_bytes);
}

int audio_play(AudioBuffer *buffer, bool loop) {
    const AudioLock lock(buffer->device);
    buffer->loop = loop;
    buffer->playing = true;
#ifdef __EMSCRIPTEN__
    if (!loop && buffer->rate > 0) {
        const uint32_t duration_ms = static_cast<uint32_t>((static_cast<uint64_t>(buffer->size) * 1000u) / buffer->rate);
        buffer->web_end_ms = gex_milliseconds() + duration_ms + 100u;
    } else {
        buffer->web_end_ms = 0;
    }
#endif
    return 0;
}

int audio_seek(AudioBuffer *buffer, uint32_t position) {
    if (position >= buffer->size)
        return invalid_parameter;
    const AudioLock lock(buffer->device);
    buffer->cursor = position;
    buffer->remainder = 0;
    return 0;
}

static void update_gains(AudioBuffer *buffer) {
    const auto gain = [](long attenuation) {
        return attenuation <= -10000 ? 0 : int(256 * std::pow(10.0, attenuation / 2000.0));
    };
    buffer->left_gain = gain(buffer->level - std::max<int32_t>(0, buffer->balance));
    buffer->right_gain = gain(buffer->level + std::min<int32_t>(0, buffer->balance));
}

int audio_volume(AudioBuffer *buffer, int32_t level) {
    if (level < -10000 || level > 0)
        return invalid_parameter;
    const AudioLock lock(buffer->device);
    buffer->level = level;
    update_gains(buffer);
    return 0;
}

int audio_pan(AudioBuffer *buffer, int32_t balance) {
    if (balance < -10000 || balance > 10000)
        return invalid_parameter;
    const AudioLock lock(buffer->device);
    buffer->balance = balance;
    update_gains(buffer);
    return 0;
}

int audio_stop(AudioBuffer *buffer) {
    const AudioLock lock(buffer->device);
#ifdef __EMSCRIPTEN__
    buffer->web_end_ms = 0;
#endif
    buffer->playing = false;
    return 0;
}

void audio_set_master_volume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    g_master_volume_pct.store(clamped, std::memory_order_relaxed);
}

int audio_create(AudioDevice *device, uint32_t bytes, uint32_t rate, AudioBuffer **result) {
    if (!result)
        return invalid_parameter;
    *result = nullptr;
    if (!device || !bytes || rate < 100 || rate > 100000)
        return invalid_parameter;
    std::unique_ptr<unsigned char[]> pcm(new (std::nothrow) unsigned char[bytes]);
    if (!pcm)
        return out_of_memory;
    std::fill_n(pcm.get(), bytes, 128);

    const AudioLock lock(device);
    auto *buffer = new (std::nothrow)
        AudioBuffer{device, device->buffers, std::move(pcm), static_cast<unsigned>(bytes), static_cast<unsigned>(rate)};
    if (!buffer)
        return out_of_memory;
    ++device->references;
    device->buffers = *result = buffer;
    return 0;
}

int audio_open(AudioDevice **result) {
    if (!result)
        return invalid_parameter;
    *result = nullptr;
    std::unique_ptr<AudioDevice> device(new (std::nothrow) AudioDevice{});
    if (!device)
        return out_of_memory;
    device->output = pcm_open(mix, device.get());
    if (!device->output)
        return no_driver;
    device->output->set_activity_callback([](void *context) {
        for (auto *buffer = static_cast<AudioDevice *>(context)->buffers; buffer; buffer = buffer->next)
            if (buffer->playing)
                return true;
        return false;
    });
    device->output->refresh_activity();
    *result = device.release();
    return 0;
}

bool audio_retry_open(const char *message, const char *title) {
    std::fprintf(stderr, "%s: %s\n", title, message);
    return false;
}
