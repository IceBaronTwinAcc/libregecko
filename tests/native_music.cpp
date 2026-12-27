#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/audio.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/music_stream.h"
#include "gex/engine/sound_worker.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstdarg>
#include <cstdlib>
#include <cstdio>
#include <cstring>

struct AudioBuffer {
    std::array<unsigned char, 0x5622> data;
    uint32_t position = 0;
    bool playing = false;
    int32_t volume = 0;
};

namespace {
AudioBuffer output{};
struct File {
    std::array<unsigned char, 0x20000> data;
    uint32_t cursor = 0, size = 0;
    bool open = false;
} input{};
int errors, closes, releases;
bool stream_locked, check_worker_refill, check_worker_voice;
} // namespace

extern "C" {
extern AudioBuffer *music_stream_audio_buffer;
extern int music_stream_buffer_half_state;
void SoundThread();
void VFX_DoPlay() {
    assert(check_worker_voice && !stream_locked);
    gex_lock_audio_stream();
    assert(gMusicStreamReady && gVoiceEffectRequestPending == 49);
    gMusicPlaybackPaused = 1;
    gAudioWorkerStopRequested = 1;
    gex_unlock_audio_stream();
    check_worker_voice = false;
}
}

void gex_lock_audio_stream() {
    assert(!stream_locked);
    stream_locked = true;
}
void gex_unlock_audio_stream() {
    assert(stream_locked);
    stream_locked = false;
}
void gex_notify_audio_stream() {}
void gex_wait_audio_stream(bool (*ready)()) {
    gex_lock_audio_stream();
    assert(ready());
    gex_unlock_audio_stream();
}
uint32_t gex_worker_milliseconds() {
    static uint32_t now;
    return now += 100;
}
void gex_sleep(uint32_t) {
    std::fputs("FAIL: in-memory music fixture unexpectedly requested a sleep\n", stderr);
    std::abort();
}
void gex_cdio_debug(const char *) {
    ++errors;
}
int gex_cdio_format_path(char *path, const char *format, ...) {
    std::va_list args;
    va_start(args, format);
    const int result = std::vsnprintf(path, 256, format, args);
    va_end(args);
    return result;
}
void *gex_cdio_open(const char *) {
    input.open = true;
    input.cursor = 0;
    return &input;
}
bool gex_cdio_read(void *file, void *destination, uint32_t size, uint32_t *count) {
    assert(file == &input && input.open);
    if (check_worker_refill) {
        assert(!stream_locked);
        gex_lock_audio_stream();
        assert(gMusicStreamReady);
        gMusicPlaybackPaused = 1;
        gAudioWorkerStopRequested = 1;
        gex_unlock_audio_stream();
        check_worker_refill = false;
    }
    *count = std::min(size, input.size - input.cursor);
    std::memcpy(destination, input.data.data() + input.cursor, *count);
    input.cursor += *count;
    return true;
}
bool gex_cdio_seek(void *file, int64_t distance, AssetOrigin origin) {
    assert(file == &input && input.open && origin == AssetOrigin::Begin);
    if (distance < 0 || static_cast<uint64_t>(distance) > input.size)
        return false;
    input.cursor = static_cast<uint32_t>(distance);
    return true;
}
bool gex_cdio_close(void *file) {
    assert(file == &input && input.open);
    input.open = false;
    ++closes;
    return true;
}
int audio_open(AudioDevice **) {
    std::abort();
}
int audio_create(AudioDevice *, uint32_t bytes, uint32_t rate, AudioBuffer **buffer) {
    assert(bytes == output.data.size() && rate == 0x5622);
    *buffer = &output;
    return 0;
}
int audio_map(AudioBuffer *buffer, uint32_t offset, uint32_t bytes, void **first, uint32_t *first_bytes, void **second,
              uint32_t *second_bytes, bool recover) {
    assert(buffer == &output && !recover && offset + bytes <= output.data.size());
    *first = output.data.data() + offset;
    *first_bytes = bytes;
    *second = nullptr;
    *second_bytes = 0;
    return 0;
}
int audio_unmap(AudioBuffer *buffer, void *, uint32_t, void *, uint32_t) {
    assert(buffer == &output);
    return 0;
}
int audio_stop(AudioBuffer *buffer) {
    assert(buffer == &output);
    buffer->playing = false;
    return 0;
}
int audio_seek(AudioBuffer *buffer, uint32_t offset) {
    assert(buffer == &output);
    buffer->position = offset;
    return 0;
}
int audio_volume(AudioBuffer *buffer, int32_t volume) {
    assert(buffer == &output);
    buffer->volume = volume;
    return 0;
}
int audio_play(AudioBuffer *buffer, bool loop) {
    assert(buffer == &output && loop);
    buffer->playing = true;
    return 0;
}
int audio_position(AudioBuffer *buffer, uint32_t *play, uint32_t *write) {
    assert(buffer == &output);
    *play = buffer->position;
    *write = 0;
    return 0;
}
int audio_status(AudioBuffer *buffer, uint32_t *status) {
    assert(buffer == &output);
    *status = buffer->playing ? audio_playing : 0;
    return 0;
}
void audio_release(AudioBuffer *buffer) {
    assert(buffer == &output);
    output.playing = false;
    ++releases;
}

int main() {
    input.size = input.data.size();
    for (uint32_t i = 0; i < input.size; ++i)
        input.data[i] = i % 251;
    gMusicAppliedVolume = -2300;
    music_stream_buffer_half_state = 100;
    SoundThreadOpenMusic();
    assert(music_stream_audio_buffer == &output && gMusicStreamFileHandle == &input);
    assert(output.playing && output.volume == -2300);
    assert(std::equal(output.data.begin(), output.data.begin() + 0x2b11, input.data.begin()));
    assert(gMusicStreamWriteOffset == 0xe000 && gMusicPlaybackOffset == 0x2b11 && gMusicStreamReadOffset == 0xb4ef);

    gMusicPlaybackVolume = -1000;
    gex_music_set_pause_fade(256, 1);
    assert(gex_music_pause_fading() == 1 && gex_music_effective_volume() == -1000 && output.volume == -1000);
    gex_music_set_pause_fade(128, 1);
    assert(gex_music_effective_volume() == -1602 && output.volume == -1602);
    gex_music_set_pause_fade(64, 1);
    assert(output.volume < -1602 && output.volume > -10000);
    gex_music_set_pause_fade(0, 0);
    assert(gex_music_pause_fading() == 0 && gex_music_effective_volume() == -10000 && output.volume == -10000);
    gMusicPlaybackVolume = -10000;
    gex_music_set_pause_fade(128, 1);
    assert(gex_music_effective_volume() == -10000 && output.volume == -10000);
    gMusicPlaybackVolume = -2300;
    gex_music_set_pause_fade(256, 0);
    assert(gex_music_pause_fading() == 0 && gex_music_effective_volume() == -2300 && output.volume == -2300);

    gMusicStreamWriteOffset = 0xfffd;
    gMusicStreamReadOffset = 100;
    input.cursor = 0;
    music_refill_stream_buffer();
    assert(gMusicStreamWriteOffset == 0x1ffd && gMusicStreamReadOffset == 0x2064);
    assert(std::equal(gMusicStreamInputBuffer + 0xfffd, gMusicStreamInputBuffer + 0x10000, input.data.begin()));
    assert(std::equal(gMusicStreamInputBuffer, gMusicStreamInputBuffer + 0x1ffd, input.data.begin() + 3));

    gMusicPlaybackOffset = 0xfffd;
    gMusicStreamReadOffset = 7;
    music_copy_stream_to_playback_buffer(0);
    assert(std::equal(output.data.begin(), output.data.begin() + 7, input.data.begin()));
    assert(std::all_of(output.data.begin() + 7, output.data.begin() + 0x2b11,
                       [](unsigned char byte) { return byte == 0x80; }));
    assert(gMusicPlaybackOffset == 4 && !gMusicStreamReadOffset);

    input.cursor = input.size - 4;
    gMusicLoopOffset = -1;
    gMusicStreamWriteOffset = 0;
    music_refill_stream_buffer();
    assert(!gMusicStreamFileHandle && !input.open && closes == 1);
    assert(gMusicStreamWriteOffset == 4 && gMusicStreamReadOffset == 4);
    gMusicPlaybackOffset = 0;
    gMusicWorkerStopRequested = 1;
    output.position = 0;
    SoundThreadCloseMusic();
    assert(!releases && !gMusicStreamReadOffset && !gMusicWorkerStopRequested);
    assert(std::equal(output.data.begin() + 0x2b11, output.data.begin() + 0x2b15, input.data.end() - 4));
    output.position = 0x2b11;
    SoundThreadCloseMusic();
    assert(music_stream_audio_buffer == &output && !releases && gMusicStreamDrainPending == 1 &&
           gMusicWorkerStopRequested == 1);
    assert(std::all_of(output.data.begin(), output.data.begin() + 0x2b11,
                       [](unsigned char byte) { return byte == 0x80; }));
    output.position = 0;
    SoundThreadCloseMusic();
    assert(!music_stream_audio_buffer && releases == 1 && !gMusicStreamDrainPending && !errors);

    input.open = true;
    input.cursor = 0;
    gMusicStreamFileHandle = &input;
    gMusicStreamWriteOffset = gMusicStreamReadOffset = 0;
    music_stream_buffer_half_state = 0;
    gAudioDevice = reinterpret_cast<AudioDevice *>(&output);
    gAudioWorkerStopRequested = gMusicPlaybackPaused = 0;
    gMusicStreamReady = 1;
    check_worker_refill = true;
    SoundThread();
    assert(!check_worker_refill && !stream_locked && !gMusicStreamReady && gMusicStreamReadOffset == 0x2000);
    gex_cdio_close(gMusicStreamFileHandle);
    gMusicStreamFileHandle = nullptr;
    gVoiceEffectRequestPending = 49;
    gAudioWorkerStopRequested = gMusicPlaybackPaused = 0;
    gMusicStreamReady = 1;
    check_worker_voice = true;
    SoundThread();
    assert(!check_worker_voice && !stream_locked && !gMusicStreamReady && !gVoiceEffectRequestPending);
    gAudioDevice = nullptr;
    return 0;
}
