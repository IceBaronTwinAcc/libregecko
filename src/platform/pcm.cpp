#include "pcm_output.h"
#include "pcm_output_state.h"
#ifdef __EMSCRIPTEN__
#include "gex/platform/timer.h"
#endif

#ifdef __DREAMCAST__
#include <arch/timer.h>
#include <dc/sound/aica_comm.h>
#include <dc/sound/sfxmgr.h>
#include <dc/sound/sound.h>
#include <kos/thread.h>
#include <vector>
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <memory>
#include <new>

#ifdef __DREAMCAST__
void dc_pcm_set_master_volume(int percent);
#endif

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
#ifdef __DREAMCAST__
    uint32_t aica_spu_addr{0};
    int aica_chn{-1};
    uint64_t aica_end_ms{0};
    bool aica_dirty{true};
    uint32_t aica_generation{0};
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

        const int master_pct = g_master_volume_pct.load(std::memory_order_relaxed);
        for (std::size_t i = 0; i < count * 2; ++i) {
#ifdef __DREAMCAST__
            const std::int32_t v = accum[i];
#else
            const std::int32_t v =
                (master_pct == 100)
                    ? accum[i]
                    : static_cast<std::int32_t>((static_cast<std::int64_t>(accum[i]) * master_pct) / 100);
#endif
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
#ifdef __DREAMCAST__
        (void)master_pct;
#endif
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
static constexpr uint64_t kAicaRetireGraceMs = 25u;    // Wait for ARM7 to process AICA_CH_CMD_STOP before reuse.

struct AicaRetiredResource {
    uint32_t spu_addr;
    int chn;
    uint64_t ready_ms;
};

static std::mutex g_aica_retire_mutex;
static std::vector<AicaRetiredResource> g_aica_retired;

static void aica_reap_retired_locked(uint64_t now) {
    std::size_t write_idx = 0;
    for (std::size_t i = 0; i < g_aica_retired.size(); ++i) {
        const auto &entry = g_aica_retired[i];
        if (now >= entry.ready_ms) {
            if (entry.chn >= 0)
                snd_sfx_chn_free(entry.chn);
            if (entry.spu_addr != 0)
                snd_mem_free(entry.spu_addr);
        } else {
            g_aica_retired[write_idx++] = entry;
        }
    }
    g_aica_retired.resize(write_idx);
}

static void aica_retire(int chn, uint32_t spu_addr) {
    if (chn >= 0)
        snd_sfx_stop(chn);
    if (chn < 0 && spu_addr == 0)
        return;
    const uint64_t now = timer_ms_gettime64();
    std::lock_guard<std::mutex> guard(g_aica_retire_mutex);
    aica_reap_retired_locked(now);
    g_aica_retired.push_back(AicaRetiredResource{spu_addr, chn, now + kAicaRetireGraceMs});
}

static uint32_t aica_alloc_spu(std::size_t bytes) {
    for (int attempt = 0; attempt < 30; ++attempt) {
        bool has_pending = false;
        {
            std::lock_guard<std::mutex> guard(g_aica_retire_mutex);
            aica_reap_retired_locked(timer_ms_gettime64());
            const uint32_t addr = snd_mem_malloc(bytes);
            if (addr != 0)
                return addr;
            has_pending = !g_aica_retired.empty();
        }
        if (!has_pending)
            break;
        thd_sleep(1);
    }
    return 0;
}

static int aica_alloc_channel() {
    for (int attempt = 0; attempt < 30; ++attempt) {
        bool has_pending = false;
        {
            std::lock_guard<std::mutex> guard(g_aica_retire_mutex);
            aica_reap_retired_locked(timer_ms_gettime64());
            const int chn = snd_sfx_chn_alloc();
            if (chn >= 0)
                return chn;
            has_pending = !g_aica_retired.empty();
        }
        if (!has_pending)
            break;
        thd_sleep(1);
    }
    return -1;
}

static void aica_stop_channel(AudioBuffer *buffer) {
    if (buffer->aica_chn >= 0) {
        aica_retire(buffer->aica_chn, 0);
        buffer->aica_chn = -1;
        buffer->aica_end_ms = 0;
    }
}

static void aica_unload_buffer(AudioBuffer *buffer) {
    const int chn = buffer->aica_chn;
    const uint32_t spu_addr = buffer->aica_spu_addr;
    buffer->aica_chn = -1;
    buffer->aica_end_ms = 0;
    buffer->aica_spu_addr = 0;
    buffer->aica_dirty = true;
    ++buffer->aica_generation;
    aica_retire(chn, spu_addr);
}

static uint32_t aica_upload_pcm(const unsigned char *pcm_u8, unsigned size) {
    if (!pcm_u8 || size == 0 || size > kAicaMaxSfxSamples)
        return 0;
    // Always append at least 32 zero-padding bytes past loopend so AICA linear interpolation
    // smoothly terminates on silence and never reads adjacent SPU RAM.
    const std::size_t padded = ((static_cast<std::size_t>(size) + 32u) + 31u) & ~std::size_t{31u};
    std::unique_ptr<std::uint8_t[]> signed_pcm(new (std::nothrow) std::uint8_t[padded]);
    if (!signed_pcm)
        return 0;
    for (unsigned i = 0; i < size; ++i)
        signed_pcm[i] = static_cast<std::uint8_t>(pcm_u8[i] ^ 0x80u);
    std::memset(signed_pcm.get() + size, 0, padded - size);
    const uint32_t spu_addr = aica_alloc_spu(padded);
    if (spu_addr == 0)
        return 0;
    dc_spu_memload(spu_addr, signed_pcm.get(), padded);
    return spu_addr;
}

static void aica_start_channel(int chn, uint32_t spu_addr, unsigned size, unsigned rate, int vol, int pan) {
    AICA_CMDSTR_CHANNEL(tmp, cmd, chan);
    std::memset(tmp, 0, sizeof(tmp));
    cmd->cmd = AICA_CMD_CHAN;
    cmd->timestamp = 0;
    cmd->size = AICA_CMDSTR_CHANNEL_SIZE;
    cmd->cmd_id = static_cast<uint32>(chn);
    chan->cmd = AICA_CH_CMD_START;
    chan->base = spu_addr;
    chan->type = AICA_SM_8BIT;
    chan->length = size;
    chan->loop = 0;
    chan->loopstart = 0;
    chan->loopend = size;
    chan->freq = rate;
    chan->vol = static_cast<uint32>(vol);
    chan->pan = static_cast<uint32>(pan);
    snd_sh4_to_aica(tmp, cmd->size);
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
        aica_stop_channel(buffer);
    }
#endif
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
#ifdef __DREAMCAST__
    if (buffer->aica_spu_addr != 0 || buffer->aica_chn >= 0) {
        aica_unload_buffer(buffer);
    } else {
        buffer->aica_dirty = true;
        ++buffer->aica_generation;
    }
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

#ifdef __DREAMCAST__
static int aica_vol_from_level(int32_t level) {
    const int master_pct = g_master_volume_pct.load(std::memory_order_relaxed);
    if (level <= -10000 || master_pct <= 0)
        return 0;
    // 130.0 (~51% of AICA 16-bit DAC full scale) paired with music/FMV stream vol 150
    // keeps in-game SFX balanced with music and FMVs while preserving DAC headroom.
    const double base = 130.0 * (static_cast<double>(master_pct) / 100.0);
    return std::clamp(static_cast<int>(std::lround(base * std::pow(10.0, level / 2000.0))), 0, 255);
}

static int aica_pan_from_balance(int32_t balance) {
    // AICA DIPAN uses 3 dB per 8 pan units (|pan - 128| >> 3). balance is in hundredths of dB.
    return std::clamp(128 + static_cast<int>((static_cast<int64_t>(balance) * 8) / 300), 0, 255);
}
#endif

int audio_play(AudioBuffer *buffer, bool loop) {
#ifdef __DREAMCAST__
    if (!loop) {
        std::unique_ptr<unsigned char[]> pcm_copy;
        unsigned size = 0;
        unsigned rate = 0;
        uint32_t gen = 0;
        bool need_upload = false;
        bool eligible = false;
        {
            const AudioLock lock(buffer->device);
            size = buffer->size;
            rate = buffer->rate;
            gen = buffer->aica_generation;
            eligible = (size > 0 && size <= kAicaMaxSfxSamples);
            if (eligible && (buffer->aica_spu_addr == 0 || buffer->aica_dirty)) {
                need_upload = true;
                pcm_copy.reset(new (std::nothrow) unsigned char[size]);
                if (pcm_copy)
                    std::memcpy(pcm_copy.get(), buffer->pcm.get(), size);
                else
                    eligible = false;
            }
        }
        uint32_t uploaded_spu = 0;
        int allocated_chn = -1;
        if (eligible) {
            if (need_upload) {
                // Convert and upload via FIFO-paced G2 PIO outside AudioLock so DreamcastPcmOutput
                // never stalls while SFX data is transferred to SPU RAM.
                uploaded_spu = aica_upload_pcm(pcm_copy.get(), size);
                pcm_copy.reset();
            }
            if (!need_upload || uploaded_spu != 0)
                allocated_chn = aica_alloc_channel();
        }
        const AudioLock lock(buffer->device);
        if (eligible && allocated_chn >= 0 && buffer->aica_generation == gen) {
            uint32_t spu_addr = buffer->aica_spu_addr;
            if (need_upload) {
                if (uploaded_spu != 0) {
                    aica_unload_buffer(buffer);
                    buffer->aica_spu_addr = uploaded_spu;
                    buffer->aica_dirty = false;
                    spu_addr = uploaded_spu;
                    uploaded_spu = 0;
                } else {
                    spu_addr = 0;
                }
            } else {
                aica_stop_channel(buffer);
            }
            if (spu_addr != 0) {
                const int vol = aica_vol_from_level(buffer->level);
                const int pan = aica_pan_from_balance(buffer->balance);
                aica_start_channel(allocated_chn, spu_addr, size, rate, vol, pan);
                buffer->aica_chn = allocated_chn;
                allocated_chn = -1;
                buffer->aica_end_ms = timer_ms_gettime64() +
                                      (static_cast<uint64_t>(size) * 1000u) / std::max(rate, 1u) + 15u;
                buffer->loop = false;
                buffer->playing = false;
                return 0;
            }
        }
        if (allocated_chn >= 0) {
            std::lock_guard<std::mutex> guard(g_aica_retire_mutex);
            snd_sfx_chn_free(allocated_chn);
        }
        if (uploaded_spu != 0)
            aica_retire(-1, uploaded_spu);
        buffer->loop = false;
        buffer->playing = true;
        return 0;
    }
    const AudioLock lock(buffer->device);
    if (buffer->aica_spu_addr != 0 || buffer->aica_chn >= 0)
        aica_unload_buffer(buffer);
    buffer->loop = true;
    buffer->playing = true;
    return 0;
#else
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
#endif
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
#ifdef __EMSCRIPTEN__
    buffer->web_end_ms = 0;
#endif
    buffer->playing = false;
    return 0;
}

void audio_set_master_volume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    g_master_volume_pct.store(clamped, std::memory_order_relaxed);
#ifdef __DREAMCAST__
    dc_pcm_set_master_volume(clamped);
#endif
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
