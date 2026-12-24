#include "gex/platform/audio.h"
#include "audio_gain.h"
#include "spu_transfer.h"
#include "frame_diagnostics.h"

#include <arch/timer.h>
#include <arch/types.h>
#include <dc/sound/aica_comm.h>
#include <dc/sound/sfxmgr.h>
#include <dc/sound/sound.h>
#include <kos/thread.h>

#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>

struct AudioDevice {
    AudioBuffer *buffers{};
    unsigned references{1};
    kthread_t *poll_thread{};
    unsigned streaming_voices{};
    bool closing{};
};

struct AudioBuffer {
    AudioDevice *device;
    AudioBuffer *next;
    std::unique_ptr<std::uint8_t[]> pcm;
    unsigned size;
    unsigned rate;
    unsigned cursor{};
    unsigned origin{};
    unsigned length{};
    unsigned last_pos{};
    unsigned queued{};
    std::uint64_t started_ms{};
    int level{};
    int pan{};
    int channel{-1};
    std::uint32_t spu{};
    bool loop{};
    bool streamed{};
};

namespace {

constexpr int invalid_parameter = -1;
constexpr int out_of_memory = -2;
constexpr int no_driver = -3;
constexpr unsigned max_direct_samples = 65504;
constexpr unsigned stream_half = 16384;
constexpr unsigned stream_length = 2 * stream_half;
constexpr unsigned command_grace_ms = 25;

std::mutex audio_mutex;
std::condition_variable stream_changed;
AudioDevice *active_device{};
int master_volume = 100;

struct RetiredVoice {
    std::uint32_t spu{};
    std::uint64_t ready_ms{};
};
std::array<RetiredVoice, 64> retired;

void reap_voices() {
    const auto now = timer_ms_gettime64();
    for (unsigned channel = 0; channel < retired.size(); ++channel) {
        auto &voice = retired[channel];
        if (voice.spu && now >= voice.ready_ms) {
            snd_sfx_chn_free(channel);
            snd_mem_free(voice.spu);
            voice = {};
        }
    }
}

void stop_voice(AudioBuffer &buffer) {
    if (buffer.channel < 0)
        return;
    snd_sfx_stop(buffer.channel);
    retired[buffer.channel] = {buffer.spu, timer_ms_gettime64() + command_grace_ms};
    if (buffer.streamed)
        --buffer.device->streaming_voices;
    buffer.spu = 0;
    buffer.channel = -1;
}

void send_voice_command(const AudioBuffer &buffer, unsigned command) {
    AICA_CMDSTR_CHANNEL(packet, cmd, channel);
    std::memset(packet, 0, sizeof(packet));
    cmd->cmd = AICA_CMD_CHAN;
    cmd->size = AICA_CMDSTR_CHANNEL_SIZE;
    cmd->cmd_id = buffer.channel;
    channel->cmd = command;
    channel->base = buffer.spu;
    channel->type = AICA_SM_8BIT;
    channel->length = buffer.length;
    channel->loop = buffer.loop || buffer.streamed;
    channel->loopend = buffer.length;
    channel->freq = buffer.rate;
    // AICA sums hardware voices before clipping. Leave room for music and overlapping full-scale effects.
    const int base_volume = buffer.loop ? gex::dc::music_voice_gain : gex::dc::one_shot_voice_gain;
    channel->vol = gex::dc::voice_volume(base_volume, master_volume, buffer.level);
    channel->pan = std::clamp(128 + buffer.pan * 8 / 300, 0, 255);
    snd_sh4_to_aica(packet, cmd->size);
}

// Fill one physical AICA range. Its endpoints are word-aligned because G2
// writes whole words, even when the engine maps an odd-sized music half.
void upload(AudioBuffer &buffer, unsigned destination, unsigned source, unsigned bytes, bool wrap) {
    alignas(32) std::uint8_t staging[1024];
    while (bytes) {
        const unsigned count = std::min<unsigned>(bytes, sizeof(staging));
        unsigned copied = 0;
        while (copied < count && source < buffer.size) {
            const unsigned run = std::min(count - copied, buffer.size - source);
            for (unsigned i = 0; i < run; ++i)
                staging[copied + i] = buffer.pcm[source + i] ^ 0x80u;
            copied += run;
            source += run;
            if (wrap && source == buffer.size)
                source = 0;
        }
        std::memset(staging + copied, 0, count - copied);
        dc_spu_memload(buffer.spu + destination, staging, count);
        destination += count;
        bytes -= count;
    }
}

void update_direct_range(AudioBuffer &buffer, const void *ptr, unsigned bytes) {
    if (!bytes)
        return;
    const unsigned offset = static_cast<const std::uint8_t *>(ptr) - buffer.pcm.get();
    unsigned physical = (offset + buffer.size - buffer.origin) % buffer.size;
    while (bytes) {
        const unsigned count = std::min(bytes, buffer.size - physical);
        const unsigned first = physical & ~3u;
        const unsigned end = (physical + count + 3u) & ~3u;
        const unsigned source = (first + buffer.origin) % buffer.size;
        upload(buffer, first, source, end - first, true);
        bytes -= count;
        physical = 0;
    }
}

void advance_voice(AudioBuffer &buffer) {
    if (buffer.channel < 0)
        return;
    const auto elapsed = timer_ms_gettime64() - buffer.started_ms;
    // The ARM firmware publishes its playhead asynchronously; an unrecycled
    // slot's old position is not meaningful until the start command is processed.
    if (elapsed < command_grace_ms)
        return;
    if (!buffer.loop && !buffer.streamed &&
        elapsed >= (std::uint64_t(buffer.length) * 1000 + buffer.rate - 1) / buffer.rate + command_grace_ms) {
        stop_voice(buffer);
        buffer.cursor = 0;
        return;
    }
    const unsigned pos = snd_get_pos(buffer.channel);
    if (pos >= buffer.length)
        return;
    if (!buffer.streamed) {
        buffer.cursor = (buffer.origin + pos) % buffer.size;
        return;
    }
    const unsigned delta = (pos + stream_length - buffer.last_pos) % stream_length;
    if (!buffer.loop && delta >= buffer.size - buffer.cursor) {
        stop_voice(buffer);
        buffer.cursor = 0;
        return;
    }
    buffer.cursor = (buffer.cursor + delta) % buffer.size;
    if ((pos < stream_half) != (buffer.last_pos < stream_half)) {
        // Only refill the half whose samples have already reached the hardware.
        const unsigned write = buffer.last_pos & stream_half;
        upload(buffer, write, buffer.queued, stream_half, buffer.loop);
        if (buffer.loop)
            buffer.queued = (buffer.queued + stream_half) % buffer.size;
        else
            buffer.queued += std::min(stream_half, buffer.size - buffer.queued);
    }
    buffer.last_pos = pos;
}

void *poll_long_voices(void *context) {
    auto &device = *static_cast<AudioDevice *>(context);
    std::unique_lock<std::mutex> lock(audio_mutex);
    for (;;) {
        stream_changed.wait(lock, [&] { return device.closing || device.streaming_voices; });
        if (device.closing)
            return nullptr;
        for (auto *buffer = device.buffers; buffer; buffer = buffer->next)
            if (buffer->streamed)
                advance_voice(*buffer);
        lock.unlock();
        thd_sleep(10);
        lock.lock();
    }
}

int start_voice(AudioBuffer &buffer, bool loop) {
    const unsigned remaining = buffer.size - buffer.cursor;
    buffer.loop = loop;
    buffer.streamed = (loop ? buffer.size : remaining) > max_direct_samples;
    buffer.origin = buffer.cursor;
    buffer.length = buffer.streamed ? stream_length : (loop ? buffer.size : remaining);
    buffer.last_pos = 0;

    if (buffer.streamed && !buffer.device->poll_thread) {
        buffer.device->poll_thread = thd_create(0, poll_long_voices, buffer.device);
        if (!buffer.device->poll_thread) {
            std::fputs("[GEX DC] Could not start AICA upload thread\n", stderr);
            return no_driver;
        }
    }

    // Keep at least one silent G2 burst after a one-shot for interpolation.
    const unsigned allocation = (buffer.length + 63) & ~31u;
    for (unsigned attempt = 0; attempt <= command_grace_ms; ++attempt) {
        reap_voices();
        buffer.channel = snd_sfx_chn_alloc();
        if (buffer.channel >= 0) {
            buffer.spu = snd_mem_malloc(allocation);
            if (buffer.spu)
                break;
            snd_sfx_chn_free(buffer.channel);
            buffer.channel = -1;
        }
        if (std::none_of(retired.begin(), retired.end(), [](const auto &voice) { return voice.spu != 0; }))
            break;
        thd_sleep(1);
    }
    if (buffer.channel < 0) {
        std::fputs("[GEX DC] No AICA channel or sound RAM available\n", stderr);
        return out_of_memory;
    }
    upload(buffer, 0, buffer.origin, allocation, loop);
    if (buffer.streamed) {
        buffer.queued =
            loop ? (buffer.origin + stream_length) % buffer.size : buffer.origin + std::min(stream_length, remaining);
        ++buffer.device->streaming_voices;
        stream_changed.notify_one();
    }
    buffer.started_ms = timer_ms_gettime64();
    send_voice_command(buffer, AICA_CH_CMD_START);
    return 0;
}

} // namespace

int audio_open(AudioDevice **result) {
    if (!result)
        return invalid_parameter;
    *result = nullptr;
    std::lock_guard<std::mutex> guard(audio_mutex);
    if (active_device || snd_init() < 0)
        return no_driver;
    active_device = new (std::nothrow) AudioDevice;
    *result = active_device;
    return active_device ? 0 : out_of_memory;
}

void audio_release(AudioDevice *device) {
    {
        std::lock_guard<std::mutex> guard(audio_mutex);
        if (--device->references)
            return;
        device->closing = true;
        stream_changed.notify_one();
    }
    if (device->poll_thread)
        thd_join(device->poll_thread, nullptr);
    std::lock_guard<std::mutex> guard(audio_mutex);
    active_device = nullptr;
    delete device;
}

void audio_release(AudioBuffer *buffer) {
    auto *device = buffer->device;
    {
        std::lock_guard<std::mutex> guard(audio_mutex);
        stop_voice(*buffer);
        auto **link = &device->buffers;
        while (*link != buffer)
            link = &(*link)->next;
        *link = buffer->next;
    }
    delete buffer;
    audio_release(device);
}

int audio_create(AudioDevice *device, std::uint32_t bytes, std::uint32_t rate, AudioBuffer **result) {
    if (!result)
        return invalid_parameter;
    *result = nullptr;
    if (!device || !bytes || rate < 100 || rate > 100000)
        return invalid_parameter;
    auto pcm = std::unique_ptr<std::uint8_t[]>(new (std::nothrow) std::uint8_t[bytes]);
    if (!pcm)
        return out_of_memory;
    std::memset(pcm.get(), 0x80, bytes);
    std::lock_guard<std::mutex> guard(audio_mutex);
    auto *buffer = new (std::nothrow) AudioBuffer{device, device->buffers, std::move(pcm), bytes, rate};
    if (!buffer)
        return out_of_memory;
    ++device->references;
    device->buffers = *result = buffer;
    return 0;
}

int audio_map(AudioBuffer *buffer, std::uint32_t offset, std::uint32_t bytes, void **first, std::uint32_t *first_bytes,
              void **second, std::uint32_t *second_bytes, bool) {
    if (!first || !first_bytes || offset >= buffer->size || bytes > buffer->size || !second || !second_bytes)
        return invalid_parameter;
    audio_mutex.lock();
    *first = buffer->pcm.get() + offset;
    *first_bytes = std::min(bytes, buffer->size - offset);
    *second_bytes = bytes - *first_bytes;
    *second = *second_bytes ? buffer->pcm.get() : nullptr;
    return 0;
}

int audio_unmap(AudioBuffer *buffer, void *first, std::uint32_t first_bytes, void *second, std::uint32_t second_bytes) {
    if (buffer->channel >= 0 && buffer->loop && !buffer->streamed) {
        update_direct_range(*buffer, first, first_bytes);
        update_direct_range(*buffer, second, second_bytes);
    }
    audio_mutex.unlock();
    return 0;
}

int audio_upload(AudioBuffer *buffer, std::uint32_t offset, const void *data, std::uint32_t bytes, bool recover) {
    if (!buffer || (bytes && !data))
        return invalid_parameter;
    if (!bytes)
        return 0;
    void *first, *second;
    std::uint32_t first_bytes, second_bytes;
    const int result = audio_map(buffer, offset, bytes, &first, &first_bytes, &second, &second_bytes, recover);
    if (result != 0)
        return result;
    std::memcpy(first, data, first_bytes);
    if (second_bytes)
        std::memcpy(second, static_cast<const std::uint8_t *>(data) + first_bytes, second_bytes);
    return audio_unmap(buffer, first, first_bytes, second, second_bytes);
}

int audio_play(AudioBuffer *buffer, bool loop) {
    const gex::dc::FrameWorkScope profile(gex::dc::FrameWork::audio_device);
    std::lock_guard<std::mutex> guard(audio_mutex);
    stop_voice(*buffer);
    return start_voice(*buffer, loop);
}

int audio_stop(AudioBuffer *buffer) {
    std::lock_guard<std::mutex> guard(audio_mutex);
    advance_voice(*buffer);
    stop_voice(*buffer);
    return 0;
}

int audio_seek(AudioBuffer *buffer, std::uint32_t position) {
    if (position >= buffer->size)
        return invalid_parameter;
    std::lock_guard<std::mutex> guard(audio_mutex);
    const bool playing = buffer->channel >= 0;
    stop_voice(*buffer);
    buffer->cursor = position;
    return playing ? start_voice(*buffer, buffer->loop) : 0;
}

int audio_position(AudioBuffer *buffer, std::uint32_t *play, std::uint32_t *write) {
    const gex::dc::FrameWorkScope profile(gex::dc::FrameWork::audio_device);
    std::lock_guard<std::mutex> guard(audio_mutex);
    advance_voice(*buffer);
    if (play)
        *play = buffer->cursor;
    if (write)
        *write = buffer->cursor;
    return 0;
}

int audio_status(AudioBuffer *buffer, std::uint32_t *flags) {
    const gex::dc::FrameWorkScope profile(gex::dc::FrameWork::audio_device);
    if (!flags)
        return invalid_parameter;
    std::lock_guard<std::mutex> guard(audio_mutex);
    advance_voice(*buffer);
    *flags = buffer->channel >= 0 ? audio_playing | (buffer->loop ? audio_looping : 0) : 0;
    return 0;
}

int audio_volume(AudioBuffer *buffer, std::int32_t level) {
    const gex::dc::FrameWorkScope profile(gex::dc::FrameWork::audio_device);
    if (level < -10000 || level > 0)
        return invalid_parameter;
    std::lock_guard<std::mutex> guard(audio_mutex);
    buffer->level = level;
    if (buffer->channel >= 0)
        send_voice_command(*buffer, AICA_CH_CMD_UPDATE | AICA_CH_UPDATE_SET_VOL);
    return 0;
}

int audio_pan(AudioBuffer *buffer, std::int32_t pan) {
    const gex::dc::FrameWorkScope profile(gex::dc::FrameWork::audio_device);
    if (pan < -10000 || pan > 10000)
        return invalid_parameter;
    std::lock_guard<std::mutex> guard(audio_mutex);
    buffer->pan = pan;
    if (buffer->channel >= 0)
        send_voice_command(*buffer, AICA_CH_CMD_UPDATE | AICA_CH_UPDATE_SET_PAN);
    return 0;
}

void audio_set_master_volume(int percent) {
    std::lock_guard<std::mutex> guard(audio_mutex);
    master_volume = std::clamp(percent, 0, 100);
    if (active_device)
        for (auto *buffer = active_device->buffers; buffer; buffer = buffer->next)
            if (buffer->channel >= 0)
                send_voice_command(*buffer, AICA_CH_CMD_UPDATE | AICA_CH_UPDATE_SET_VOL);
}

bool audio_retry_open(const char *message, const char *title) {
    std::fprintf(stderr, "%s: %s\n", title, message);
    return false;
}
