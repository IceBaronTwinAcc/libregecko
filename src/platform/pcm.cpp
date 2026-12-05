#include "pcm_output.h"
#include "pcm_output_state.h"

#ifdef __DREAMCAST__
#include <arch/timer.h>
#include <dc/sound/sfxmgr.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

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
#ifdef __DREAMCAST__
    sfxhnd_t aica_hnd{SFXHND_INVALID};
    int aica_chn{-1};
    uint64_t aica_end_ms{0};
    bool aica_dirty{true};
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

namespace {

constexpr int invalid_parameter = -1;
constexpr int out_of_memory = -2;
constexpr int no_driver = -3;

struct AudioLock {
    explicit AudioLock(const AudioDevice *device) : output(device->output) {
        pcm_lock(output);
    }
    ~AudioLock() {
        pcm_unlock(output);
    }
    const PcmHandle output;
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

        for (std::size_t i = 0; i < count * 2; ++i) {
            const std::int32_t v = accum[i];
            out_chunk[i] = static_cast<int16_t>(v < -32768 ? -32768 : (v > 32767 ? 32767 : v));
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

#ifdef __DREAMCAST__
static constexpr unsigned kAicaMaxSfxSamples = 65504u; // Largest 32-byte-aligned count <= AICA 65534 sample limit.

static void aica_stop_channel(AudioBuffer *buffer) {
    if (buffer->aica_chn >= 0) {
        if (timer_ms_gettime64() < buffer->aica_end_ms)
            snd_sfx_stop(buffer->aica_chn);
        buffer->aica_chn = -1;
        buffer->aica_end_ms = 0;
    }
}

static void aica_unload_buffer(AudioBuffer *buffer) {
    aica_stop_channel(buffer);
    if (buffer->aica_hnd != SFXHND_INVALID) {
        snd_sfx_unload(buffer->aica_hnd);
        buffer->aica_hnd = SFXHND_INVALID;
    }
    buffer->aica_dirty = true;
}

static bool aica_ensure_uploaded(AudioBuffer *buffer) {
    if (buffer->size == 0 || buffer->size > kAicaMaxSfxSamples)
        return false;
    if (buffer->aica_hnd != SFXHND_INVALID && !buffer->aica_dirty)
        return true;
    aica_unload_buffer(buffer);
    const std::size_t padded = (static_cast<std::size_t>(buffer->size) + 31u) & ~std::size_t{31u};
    std::unique_ptr<char[]> signed_pcm(new (std::nothrow) char[padded]);
    if (!signed_pcm)
        return false;
    const unsigned char *src = buffer->pcm.get();
    for (unsigned i = 0; i < buffer->size; ++i)
        signed_pcm[i] = static_cast<char>(src[i] ^ 0x80u);
    if (padded > buffer->size)
        std::memset(signed_pcm.get() + buffer->size, 0, padded - buffer->size);
    buffer->aica_hnd = snd_sfx_load_raw_buf(signed_pcm.get(), padded, buffer->rate, 8, 1);
    if (buffer->aica_hnd == SFXHND_INVALID)
        return false;
    buffer->aica_dirty = false;
    return true;
}
#endif

void audio_release(AudioBuffer *buffer) {
    auto *device = buffer->device;
    {
        const AudioLock lock(device);
#ifdef __DREAMCAST__
        aica_unload_buffer(buffer);
#endif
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
#ifdef __DREAMCAST__
    if (buffer->aica_chn >= 0) {
        if (timer_ms_gettime64() < buffer->aica_end_ms) {
            *status = audio_playing;
            return 0;
        }
        buffer->aica_chn = -1;
        buffer->aica_end_ms = 0;
    }
#endif
    *status = buffer->playing ? (buffer->loop ? audio_playing | audio_looping : audio_playing) : 0;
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
#ifdef __DREAMCAST__
    if (buffer->aica_hnd != SFXHND_INVALID)
        aica_unload_buffer(buffer);
    else
        buffer->aica_dirty = true;
#endif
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
#ifdef __DREAMCAST__
    if (!loop && aica_ensure_uploaded(buffer)) {
        aica_stop_channel(buffer);
        const int vol = (buffer->level <= -10000)
                            ? 0
                            : std::clamp(static_cast<int>(std::lround(240.0 * std::pow(10.0, buffer->level / 2000.0))),
                                         0, 255);
        const int pan = std::clamp(128 + static_cast<int>((static_cast<int64_t>(buffer->balance) * 127) / 10000), 0, 255);
        sfx_play_data_t play{};
        play.chn = -1;
        play.idx = buffer->aica_hnd;
        play.vol = vol;
        play.pan = pan;
        play.freq = static_cast<int>(buffer->rate);
        const int chn = snd_sfx_play_ex(&play);
        if (chn >= 0) {
            buffer->aica_chn = chn;
            buffer->aica_end_ms =
                timer_ms_gettime64() + (static_cast<uint64_t>(buffer->size) * 1000u) / std::max(buffer->rate, 1u);
            buffer->loop = false;
            buffer->playing = false;
            return 0;
        }
    } else if (loop && buffer->aica_hnd != SFXHND_INVALID) {
        aica_unload_buffer(buffer);
    }
#endif
    buffer->loop = loop;
    buffer->playing = true;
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
#ifdef __DREAMCAST__
    aica_stop_channel(buffer);
#endif
    buffer->playing = false;
    return 0;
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
    *result = device.release();
    return 0;
}

bool audio_retry_open(const char *message, const char *title) {
    std::fprintf(stderr, "%s: %s\n", title, message);
    return false;
}
