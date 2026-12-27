#include "gex/engine/audio_api.h"
#include "gex/types.h"
#include "gex/platform/audio.h"
#include "gex/engine/music_stream.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

// --- sound_create_directsound ---
extern "C" int sound_create_directsound(void *guid, AudioDevice **device, void *outer) {
    *device = nullptr;
    return guid || outer ? -1 : audio_open(device);
}

// --- sound_thread ---
extern "C" {

void SoundThreadOpenMusic(void);
void SoundThreadCloseMusic(void);
void VFX_DoPlay(void);
void music_refill_stream_buffer(void);

#ifdef __EMSCRIPTEN__
void gex_sound_worker_step_once(void) {
    if (gex::active_sound_engine())
        return;
    const gex::AudioStreamGuard lock;
    if (gAudioWorkerStopRequested) {
        if (music_stream_audio_buffer) {
            audio_release(music_stream_audio_buffer);
            music_stream_audio_buffer = 0;
        }
        gMusicStreamDrainPending = 0;
        if (gVoiceEffectBuffer) {
            audio_release(gVoiceEffectBuffer);
            gVoiceEffectBuffer = 0;
        }
        music_stream_buffer_half_state = 0;
        gVoiceEffectRequestPending = 0;
        gMusicStreamReady = 0;
        gex_notify_audio_stream();
        return;
    }

    if (gMusicPlaybackPaused && !gex_music_pause_fading()) {
        if (gMusicStreamReady) {
            if (music_stream_audio_buffer)
                audio_stop(music_stream_audio_buffer);
            if (gVoiceEffectBuffer)
                audio_stop(gVoiceEffectBuffer);
            gMusicStreamReady = 0;
            gex_notify_audio_stream();
        }
        return;
    }

    if (!gMusicStreamReady) {
        gMusicStreamReady = 1;
        if (music_stream_audio_buffer && !music_stream_buffer_half_state)
            audio_play(music_stream_audio_buffer, true);
        if (gVoiceEffectBuffer)
            audio_play(gVoiceEffectBuffer, false);
    }

    uint32_t status = 0;
    if (gAudioDevice) {
        if (music_stream_buffer_half_state) {
            if (music_stream_buffer_half_state == -1 && music_stream_audio_buffer) {
                audio_release(music_stream_audio_buffer);
                music_stream_audio_buffer = 0;
                gMusicStreamDrainPending = 0;
                music_stream_buffer_half_state = 0;
            } else {
                SoundThreadOpenMusic();
                music_stream_buffer_half_state = 0;
            }
        } else if (gVoiceEffectRequestPending) {
            SoundThreadCloseMusic();
            VFX_DoPlay();
            gVoiceEffectRequestPending = 0;
        } else {
            if (gVoiceEffectBuffer) {
                if (audio_status(gVoiceEffectBuffer, &status) || !(status & audio_playing)) {
                    audio_release(gVoiceEffectBuffer);
                    gVoiceEffectBuffer = 0;
                }
            }
            SoundThreadCloseMusic();
            music_refill_stream_buffer();
        }
        const int targetVolume = gex_music_effective_volume();
        if (gMusicAppliedVolume != targetVolume) {
            gMusicAppliedVolume = targetVolume;
            if (music_stream_audio_buffer)
                audio_volume(music_stream_audio_buffer, targetVolume);
        }
    } else {
        music_stream_buffer_half_state = 0;
        gVoiceEffectRequestPending = 0;
    }
}
#endif

void SoundThread() {
    if (gex::active_sound_engine())
        return;
    uint32_t status;
    for (;;) {
        const auto start = gex_worker_milliseconds();
        bool suspend;
        bool refillMusic = false;
        bool playVoice = false;
        {
            const gex::AudioStreamGuard lock;
            if (gAudioWorkerStopRequested)
                break;
            if (gAudioDevice) {
                if (music_stream_buffer_half_state) {
                    if (music_stream_buffer_half_state == -1 && music_stream_audio_buffer) {
                        audio_release(music_stream_audio_buffer);
                        music_stream_audio_buffer = 0;
                        gMusicStreamDrainPending = 0;
                        music_stream_buffer_half_state = 0;
                    } else {
                        SoundThreadOpenMusic();
                        music_stream_buffer_half_state = 0;
                    }
                } else if (gVoiceEffectRequestPending) {
                    SoundThreadCloseMusic();
                    playVoice = true;
                } else {
                    if (gVoiceEffectBuffer) {
                        if (audio_status(gVoiceEffectBuffer, &status) || !(status & audio_playing)) {
                            audio_release(gVoiceEffectBuffer);
                            gVoiceEffectBuffer = 0;
                        }
                    }
                    SoundThreadCloseMusic();
                    refillMusic = true;
                }
                const int targetVolume = gex_music_effective_volume();
                if (gMusicAppliedVolume != targetVolume) {
                    gMusicAppliedVolume = targetVolume;
                    if (music_stream_audio_buffer)
                        audio_volume(music_stream_audio_buffer, targetVolume);
                }
            } else {
                music_stream_buffer_half_state = 0;
                gVoiceEffectRequestPending = 0;
            }
        }
        if (refillMusic)
            music_refill_stream_buffer();
        if (playVoice) {
            VFX_DoPlay();
            const gex::AudioStreamGuard lock;
            gVoiceEffectRequestPending = 0;
        }
        {
            const gex::AudioStreamGuard lock;
            // Publish the paused state only after worker-owned I/O has finished.
            suspend = gMusicPlaybackPaused != 0 && !gex_music_pause_fading();
            if (suspend) {
                if (music_stream_audio_buffer)
                    audio_stop(music_stream_audio_buffer);
                if (gVoiceEffectBuffer)
                    audio_stop(gVoiceEffectBuffer);
                gMusicStreamReady = 0;
                gex_notify_audio_stream();
            }
        }
        if (suspend) {
            for (;;) {
                {
                    const gex::AudioStreamGuard lock;
                    if (gAudioWorkerStopRequested)
                        break;
                    if (!gMusicPlaybackPaused || gex_music_pause_fading()) {
                        gMusicStreamReady = 1;
                        if (music_stream_audio_buffer && !music_stream_buffer_half_state)
                            audio_play(music_stream_audio_buffer, true);
                        if (gVoiceEffectBuffer)
                            audio_play(gVoiceEffectBuffer, false);
                        break;
                    }
                }
                gex_wait_audio_stream(
                    [] { return gAudioWorkerStopRequested || !gMusicPlaybackPaused || gex_music_pause_fading(); });
            }
        } else {
            const auto elapsed = gex_worker_milliseconds() - start;
            if (elapsed < 100)
                gex_sleep(100 - elapsed);
        }
    }
    const gex::AudioStreamGuard lock;
    if (music_stream_audio_buffer) {
        audio_release(music_stream_audio_buffer);
        music_stream_audio_buffer = 0;
    }
    gMusicStreamDrainPending = 0;
    if (gVoiceEffectBuffer) {
        audio_release(gVoiceEffectBuffer);
        gVoiceEffectBuffer = 0;
    }
    music_stream_buffer_half_state = 0;
    gVoiceEffectRequestPending = 0;
    gMusicStreamReady = 0;
    return;
}
}
