#include "gex/engine/archive_api.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/platform/audio.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/timer.h"
#include "gex/engine/spatial_sound.h"
#include "gex/engine/sound_bank.h"

#include "gex/game/globals.h"

// --- snd_create_direct_sound_buffer ---
extern "C" {
int SND_CreateDirectSoundBuffer(AudioDevice *device, AudioBuffer **buffer, uint32_t bytes, uint32_t rate) {
    if (audio_create(device, bytes, rate, buffer) == 0)
        return 1;
    *buffer = 0;
    return 0;
}
}

// --- snd_de_init ---
extern "C" {

void music_wait_for_stream_idle(void);
void music_clear_stream_wait_flag(void);
}
extern "C" void SND_DeInit(void) {
    if (auto *backend = gex::active_sound_engine()) {
        backend->deinit();
        return;
    }
    music_wait_for_stream_idle();
    if (gAudioDevice != 0) {
        AudioBuffer **slot = gSoundVoiceBuffers;
        do {
            AudioBuffer *buffer = *slot;
            if (buffer != 0) {
                audio_release(buffer);
                *slot = 0;
            }
            ++slot;
        } while (slot < gSoundVoiceBuffers + 8);
        if (gVoiceEffectBuffer != 0) {
            audio_release(gVoiceEffectBuffer);
            gVoiceEffectBuffer = 0;
        }
        if (music_stream_audio_buffer != 0) {
            audio_release(music_stream_audio_buffer);
            music_stream_audio_buffer = 0;
        }
        if (gMusicStreamFileHandle != 0) {
            gex_cdio_close(gMusicStreamFileHandle);
            gMusicStreamFileHandle = 0;
        }
        if (gSoundPreviewBuffer != 0) {
            audio_release(gSoundPreviewBuffer);
            gSoundPreviewBuffer = 0;
        }
        audio_release(gAudioDevice);
        gAudioDevice = 0;
    } else if (gMusicStreamFileHandle != 0) {
        gex_cdio_close(gMusicStreamFileHandle);
        gMusicStreamFileHandle = 0;
    }
    music_clear_stream_wait_flag();
}

// --- snd_destroy ---
extern "C" void SND_Destroy(void) {
    if (auto *backend = gex::active_sound_engine())
        backend->destroy();
    if (gSFXTable != (void *)0) {
        gex_deallocate(gSFXTable);
        gSFXTable = nullptr;
    }
}

// --- snd_fill_direct_sound_buffer ---
extern "C" {
int SND_FillDirectSoundBuffer(AudioBuffer *buffer, uint32_t offset, unsigned char *data, uint32_t bytes) {
    return audio_upload(buffer, offset, data, bytes, true) == 0;
}
}

// --- snd_init ---
extern "C" {

extern const char kStrAudioRuntimeCouldNotCreateDirectSound[];

void SetSoundEffectVolume(int, int);
void SetVoiceVolume(int, int);
void SetMusicVolume(int, int);
void SND_Init(void) {
    if (auto *backend = gex::active_sound_engine()) {
        backend->init();
        SetSoundEffectVolume(gAudioEffectsEnabledOption ? static_cast<int>(gAudioSoundEffectsVolume) : 0, 0);
        SetVoiceVolume(gAudioVoiceEnabledOption ? static_cast<int>(gAudioVoiceVolume) : 0, 0);
        SetMusicVolume(gAudioMusicEnabledOption ? static_cast<int>(gAudioMusicVolume) : 0, 0);
        return;
    }
    int i;
    AudioBuffer **p;
    gAudioDevice = 0;
    gSoundVoiceSlotIndex = 0;
    p = gSoundVoiceBuffers;
    for (i = 8; i != 0; --i) {
        *p = 0;
        ++p;
    }
    if (gAudioEffectsEnabledOption != 0)
        SetSoundEffectVolume((int)gAudioSoundEffectsVolume, 0);
    else
        SetSoundEffectVolume(0, 0);
    if (gAudioVoiceEnabledOption != 0)
        SetVoiceVolume((int)gAudioVoiceVolume, 0);
    else
        SetVoiceVolume(0, 0);
    if (gAudioMusicEnabledOption != 0)
        SetMusicVolume((int)gAudioMusicVolume, 0);
    else
        SetMusicVolume(0, 0);

    i = audio_open(&gAudioDevice);
    if (i == 0)
        return;
    gAudioDevice = 0;
    gex_cdio_debug(kStrAudioRuntimeCouldNotCreateDirectSound);
}
}

// --- snd_load_sounds ---
extern "C" {

extern "C" {}
extern "C" {
extern const unsigned char kStrAudioBankAfterSNDLoadSoundsFreeblocks[];
}
extern "C" void snd_release_level_sound_blocks(unsigned char **levelData) {
    BLOC_FreeBlocks(levelData);
    TracePrintf_Debug((const char *)kStrAudioBankAfterSNDLoadSoundsFreeblocks, nblocksFree);
}
}

// --- snd_play_object_sound_default ---
extern "C" {

extern "C" void snd_play_object_sound_default(void **object, int soundId) {
    SND_PlayObSound(object, soundId, 0x60, 0x40);
}
}

// --- snd_play_preview_sound ---
// FUNCTION: GEX 0x401d00
extern "C" {

int SND_CreateDirectSoundBuffer(AudioDevice *sound, AudioBuffer **buffer, uint32_t bytes, uint32_t rate);
int SND_FillDirectSoundBuffer(AudioBuffer *buffer, uint32_t offset, unsigned char *data, uint32_t bytes);
void SND_PlayPreviewSound(int sound, int volume) {
    if (auto *backend = gex::active_sound_engine()) {
        backend->play_preview_sound(sound, volume);
        return;
    }
    uint32_t status;
    int soundIndex;
    soundIndex = sound - 0x40;
    if (!gAudioDevice)
        return;
    if (gSoundPreviewBuffer) {
        if (soundIndex == gSoundPreviewIndex) {
            if (!audio_status(gSoundPreviewBuffer, &status) && (status & audio_playing)) {
                audio_volume(gSoundPreviewBuffer, volume);
                return;
            }
        }
        audio_release(gSoundPreviewBuffer);
        gSoundPreviewBuffer = 0;
    }
    gSoundPreviewIndex = soundIndex;
    if (SND_CreateDirectSoundBuffer(gAudioDevice, &gSoundPreviewBuffer, gSndSizes[soundIndex], 0x2b11) &&
        SND_FillDirectSoundBuffer(gSoundPreviewBuffer, 0, gSNDPointerArray[soundIndex], gSndSizes[soundIndex])) {
        audio_volume(gSoundPreviewBuffer, volume);
        audio_play(gSoundPreviewBuffer, false);
    }
}
}

// --- snd_play_sound ---
extern "C" {

extern char kStrAudioSoundDebugFormat[];

void assert_fail(const char *, ...);
int SND_CreateDirectSoundBuffer(AudioDevice *, AudioBuffer **, uint32_t, uint32_t);
int SND_FillDirectSoundBuffer(AudioBuffer *, uint32_t, unsigned char *, uint32_t);
}

extern "C" void snd_play_sound_with_pan(int sound, int pan, int, int volume, int pitch, int) {
    AudioBuffer *buffer;
    unsigned int soundIndex;
    int adjustedVolume;

    if (sound == 0xe7) {
        if (++gAudioRepeatedSoundThrottleCounter != 5)
            return;
        gAudioRepeatedSoundThrottleCounter = 0;
    }
    if (gTransitionLevelId == 0x8a) {
        if (sound == 0x46)
            return;
        if (sound == 0x7a) {
            if (++gAudioTransitionSoundThrottleCounter != 3)
                return;
            gAudioTransitionSoundThrottleCounter = 0;
        }
    }

    soundIndex = sound - 0x40;
    if (auto *backend = gex::active_sound_engine()) {
        if (gAudioSoundEffectsPlaybackEnabled && soundIndex < gex::sound_count)
            backend->play_sfx(sound, volume, pan, pitch);
        return;
    }
    assert_fail(kStrAudioSoundDebugFormat, soundIndex);
    if (!gAudioSoundEffectsPlaybackEnabled || !gAudioDevice || soundIndex >= 0x119)
        return;

    volume = ((volume - 128) * 2000) >> 7;
    adjustedVolume = gSoundEffectsVolume + volume;
    if (adjustedVolume <= -5000)
        return;

    AudioBuffer *oldBuffer = gSoundVoiceBuffers[gSoundVoiceSlotIndex];
    if (oldBuffer) {
        audio_release(oldBuffer);
        gSoundVoiceBuffers[gSoundVoiceSlotIndex] = 0;
    }

    if (SND_CreateDirectSoundBuffer(gAudioDevice, &buffer, gSndSizes[soundIndex], 0x2b11)) {
        if (SND_FillDirectSoundBuffer(buffer, 0, gSNDPointerArray[soundIndex], gSndSizes[soundIndex])) {
            int adjustedPan = (pan * 2000) >> 7;
            audio_volume(buffer, adjustedVolume);
            audio_pan(buffer, adjustedPan);
            audio_play(buffer, false);
        }
        AudioBuffer *savedBuffer = buffer;
        int nextSlot = gSoundVoiceSlotIndex + 1;
        gSoundVoiceSlotIndex = nextSlot;
        gSoundVoiceBuffers[nextSlot - 1] = savedBuffer;
        if (nextSlot == 8)
            gSoundVoiceSlotIndex = 0;
    }
}

// --- snd_play_sound_no_position ---
extern "C" {
extern "C" void snd_play_sound_with_pan(int, int, int, int, int, int);

extern "C" void SND_PlaySoundNoPosition(int soundId, int volume) {
    snd_play_sound_with_pan(soundId, 0, 0, volume >> 1, 0x40, 1000);
}
}

// --- snd_play_sound_with_volume ---
extern "C" {

extern "C" void SND_PlaySoundWithVolume(void **object, int soundId, int volume) {
    SND_PlayObSound(object, soundId, volume >> 1, 0x40);
}
}
