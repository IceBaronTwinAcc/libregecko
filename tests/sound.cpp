#include "gex/engine/audio_api.h"
#include "gex/engine/music_stream.h"
#include "gex/engine/sound_bank.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/video.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

#ifdef GEX_HAS_SOFTWARE_PCM
#include "../src/platform/pcm_output.h"

#include <atomic>
#include <future>
#endif

extern "C" {
extern unsigned char *gSFXTable;
extern int gAudioCurrentMusicTrack;
void SFX_Open();
void SND_Init();
int SND_FillDirectSoundBuffer(AudioBuffer *, uint32_t, unsigned char *, uint32_t);
unsigned char *SCRIPT_PlaySoundNoPosition(unsigned char *, void *);
void SND_DeInit();
void SND_Destroy();
void VFX_DoPlay();
int VFX_SetTableEntry(int, int, int);
void VFX_QueueToLoad(int);
void MUS_PlayMusic();
void MUS_StopMusic();
void music_wait_for_stream_idle();
void music_clear_stream_wait_flag();
}

#ifdef GEX_HAS_SOFTWARE_PCM
static bool test_pcm_lifecycle() {
    using namespace std::chrono;
    struct MixState {
        std::promise<void> started;
        std::atomic<unsigned> calls{0};
    } state;
    auto started = state.started.get_future();
    const auto output = pcm_open(
        [](void *context, std::uint8_t *stream, std::size_t length) {
            std::memset(stream, 0, length);
            auto &state = *static_cast<MixState *>(context);
            if (state.calls.fetch_add(1) == 0)
                state.started.set_value();
        },
        &state);
    if (!output || started.wait_for(seconds(2)) != std::future_status::ready)
        return false;

    pcm_lock(output);
    const auto calls_before_close = state.calls.load();
    std::promise<void> attempting_lock;
    auto waiting = attempting_lock.get_future();
    int protected_value = 0;
    std::thread waiter([output, &attempting_lock, &protected_value] {
        attempting_lock.set_value();
        pcm_lock(output);
        ++protected_value;
        pcm_unlock(output);
    });
    waiting.wait();
    std::thread closer([output] { pcm_close(output); });
    pcm_close(output);
    closer.join();
    const bool still_locked = protected_value == 0;
    pcm_unlock(output);
    waiter.join();
    std::this_thread::sleep_for(milliseconds(50));
    return still_locked && protected_value == 1 && state.calls.load() == calls_before_close;
}
#endif

static bool query_status(AudioBuffer *buffer, uint32_t *status) {
    return audio_status(buffer, status) == 0;
}

static bool test_voice_and_music() {
    uint32_t status;
    voice_playback_state = -10000;
    if (!VFX_SetTableEntry(0, 49, 1) || !VFX_SetTableEntry(0, 12, 0))
        return false;
    VFX_QueueToLoad(1);
    VFX_QueueToLoad(0);
    if (gVoiceEffectRequestPending != 49)
        return false;
    VFX_DoPlay();
    const bool voice = gVoiceEffectBuffer && query_status(gVoiceEffectBuffer, &status) && (status & audio_playing);
    gAudioCurrentMusicTrack = 12;
    MUS_StopMusic();
    if (music_stream_buffer_half_state != 12 || gMusicLoopOffset != -1)
        return false;
    MUS_PlayMusic();
    if (music_stream_buffer_half_state != 12 || gMusicLoopOffset != 158332)
        return false;
    gMusicAppliedVolume = -10000;
    SoundThreadOpenMusic();
    constexpr auto looping = audio_playing | audio_looping;
    if (!music_stream_audio_buffer || !gMusicStreamFileHandle || !query_status(music_stream_audio_buffer, &status) ||
        (status & looping) != looping)
        return false;
    const auto queued = gMusicStreamReadOffset;
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + seconds(2);
    while (steady_clock::now() < deadline && gMusicStreamReadOffset == queued) {
        SoundThreadCloseMusic();
        std::this_thread::sleep_for(milliseconds(10));
    }
    if (gMusicStreamReadOffset != queued - 0x2b11)
        return false;
    music_refill_stream_buffer();
    return voice && gMusicStreamReadOffset == queued - 0x2b11 + 0x2000;
}

static bool test_gameplay_effects() {
    gSoundEffectsVolume = -2500;
    for (int i = 0; i < 9; ++i) {
        int slot = gSoundVoiceSlotIndex;
        if (slot != (i % 8))
            return false;
        unsigned char operand[]{0x58, 0x01, 0};
        if (SCRIPT_PlaySoundNoPosition(operand, nullptr) != operand + sizeof(operand))
            return false;
        uint32_t status;
        if (!gSoundVoiceBuffers[slot] || !query_status(gSoundVoiceBuffers[slot], &status) || !(status & audio_playing))
            return false;
    }
    return gSoundVoiceSlotIndex == 1;
}

static bool test_worker_pause() {
    using namespace std::chrono;
    music_stream_buffer_half_state = 0;
    gex::start_sound_worker();
    music_wait_for_stream_idle();
    bool paused;
    {
        const gex::AudioStreamGuard lock;
        uint32_t status;
        paused = !gMusicStreamReady && music_stream_audio_buffer && query_status(music_stream_audio_buffer, &status) &&
                 !(status & audio_playing);
    }
    music_clear_stream_wait_flag();
    bool resumed = false;
    const auto deadline = steady_clock::now() + seconds(2);
    while (!resumed && steady_clock::now() < deadline) {
        {
            const gex::AudioStreamGuard lock;
            uint32_t status;
            resumed = gMusicStreamReady && music_stream_audio_buffer &&
                      query_status(music_stream_audio_buffer, &status) && (status & audio_playing);
        }
        if (!resumed)
            std::this_thread::sleep_for(milliseconds(10));
    }
    music_wait_for_stream_idle();
    gex::stop_sound_worker();
    return paused && resumed && !gMusicStreamReady && !music_stream_audio_buffer && !gVoiceEffectBuffer;
}

static bool test_wrapped_pcm() {
    AudioBuffer *buffer = nullptr;
    constexpr uint32_t size = 64;
    if (audio_create(gAudioDevice, size, 11025, &buffer) != 0)
        return false;
    unsigned char pcm[]{20, 40, 60, 80};
    bool ok = false;
    if (SND_FillDirectSoundBuffer(buffer, size - 2, pcm, sizeof(pcm))) {
        void *first = nullptr, *second = nullptr;
        uint32_t n1 = 0, n2 = 0;
        if (audio_map(buffer, size - 2, sizeof(pcm), &first, &n1, &second, &n2) == 0) {
            const auto *tail = static_cast<const unsigned char *>(first);
            const auto *head = static_cast<const unsigned char *>(second);
            ok = n1 == 2 && n2 == 2 && tail && head && tail[0] == pcm[0] && tail[1] == pcm[1] && head[0] == pcm[2] &&
                 head[1] == pcm[3];
            ok = audio_unmap(buffer, first, n1, second, n2) == 0 && ok;
        }
    }
    audio_release(buffer);
    return ok;
}

int main(int argc, char **argv) {
#ifdef GEX_HAS_SOFTWARE_PCM
    if (argc == 2 && std::strcmp(argv[1], "--pcm-lifecycle") == 0) {
        if (test_pcm_lifecycle())
            return 0;
        std::fputs("PCM close did not drain playback while preserving client locks\n", stderr);
        return 1;
    }
#endif
    if (argc != 2) {
        std::fputs("Run gex_sound_test <retail sample sizes> from the asset directory\n", stderr);
        return 2;
    }
    if (!gex::load_retail_sound_sizes(argv[1]))
        return 1;
    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    gex::bind_video_window(window.get());
    SND_Init();
    if (!gAudioDevice) {
        std::fputs("Recovered startup could not open an audio device\n", stderr);
        gex::bind_video_window(nullptr);
        return 1;
    }

    SFX_Open();
    if (gSFXTable)
        SND_PlayPreviewSound(0x158, -10000);
    uint32_t status = 0;
    const bool playing = gSoundPreviewBuffer && query_status(gSoundPreviewBuffer, &status) && (status & audio_playing);
    bool ended = false;
    if (playing) {
        using namespace std::chrono;
        const auto deadline = steady_clock::now() + seconds(4);
        while (steady_clock::now() < deadline && query_status(gSoundPreviewBuffer, &status)) {
            if (!(status & audio_playing)) {
                ended = true;
                break;
            }
            std::this_thread::sleep_for(milliseconds(10));
        }
    }
    const bool levels = gSoundEffectsVolume == 0 && voice_playback_state == 0 && gMusicPlaybackVolume == -500;
    const bool effects = test_gameplay_effects();
    const bool streamed = test_voice_and_music();
    const bool wrapped = test_wrapped_pcm();
    const bool worker = streamed && test_worker_pause();
    SND_DeInit();
    SND_Destroy();
    gex::bind_video_window(nullptr);
    if (!playing || !ended || !levels || !effects || !streamed || !wrapped || !worker || gAudioDevice ||
        gSoundPreviewBuffer || gVoiceEffectBuffer || music_stream_audio_buffer || gMusicStreamFileHandle || gSFXTable) {
        std::fprintf(stderr,
                     "Recovered audio failed: preview playing=%d ended=%d, levels=%d, effects=%d, streaming=%d, "
                     "wrapped PCM=%d, worker=%d, teardown=%d\n",
                     playing, ended, levels, effects, streamed, wrapped, worker,
                     !gAudioDevice && !gSoundPreviewBuffer && !gVoiceEffectBuffer && !music_stream_audio_buffer &&
                         !gMusicStreamFileHandle && !gSFXTable);
        return 1;
    }
}
