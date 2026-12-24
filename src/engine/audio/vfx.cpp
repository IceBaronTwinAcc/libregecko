#include "gex/engine/audio_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/audio.h"
#include "gex/platform/memory.h"
#include "gex/engine/sound_worker.h"

#include "gex/game/globals.h"

// --- vfx_do_play ---
extern "C" {

extern const char kStrAudioRuntimeVFXGex3VFX[];

int SND_CreateDirectSoundBuffer(AudioDevice *, AudioBuffer **, uint32_t, uint32_t);
int vfx_load_from_file(AudioBuffer *, void *, uint32_t);
}
extern "C" void VFX_DoPlay(void) {
    char filename[256];
    int request;
    {
        const gex::AudioStreamGuard lock;
        request = gVoiceEffectRequestPending;
        if (gVoiceEffectBuffer) {
            audio_release(gVoiceEffectBuffer);
            gVoiceEffectBuffer = nullptr;
        }
    }
    gex_cdio_format_path(filename, kStrAudioRuntimeVFXGex3VFX, request);
    void *hFile = gex_cdio_open(filename);
    if (!hFile)
        return;
    uint32_t fileSize;
    if (!gex_cdio_size(hFile, &fileSize)) {
        gex_cdio_debug("GEX voice asset size unavailable\n");
        gex_cdio_close(hFile);
        return;
    }

    AudioBuffer *buffer = nullptr;
    AudioDevice *device = nullptr;
    {
        const gex::AudioStreamGuard lock;
        if (gAudioDevice && gVoiceEffectRequestPending == request) {
            device = gAudioDevice;
            SND_CreateDirectSoundBuffer(device, &buffer, fileSize, 0x5622);
        }
    }
    // The local buffer retains its device while disc I/O runs without the stream lock.
    const bool loaded = buffer && vfx_load_from_file(buffer, hFile, fileSize);
    gex_cdio_close(hFile);
    if (loaded) {
        const gex::AudioStreamGuard lock;
        if (gAudioDevice == device && gVoiceEffectRequestPending == request) {
            gVoiceEffectBuffer = buffer;
            buffer = nullptr;
            audio_volume(gVoiceEffectBuffer, voice_playback_state);
            audio_play(gVoiceEffectBuffer, false);
        }
    }
    if (buffer)
        audio_release(buffer);
}

// --- vfx_is_playing ---
extern "C" {

int VFX_IsPlaying() {
    if (auto *backend = gex::active_sound_engine())
        return !gAudioVoiceEffectsPlaybackEnabled || gDemoShowing || !backend->voice_busy();
#ifdef __EMSCRIPTEN__
    gex_pump_sound_worker();
#endif
    const gex::AudioStreamGuard lock;
    return !gAudioVoiceEffectsPlaybackEnabled || gDemoShowing || gAudioWorkerStopRequested ||
           (!gVoiceEffectBuffer && !gVoiceEffectRequestPending);
}
}

// --- vfx_load_from_file ---
// VC4 orders commutative operands/registers by internal symbol numbering,

#include <memory>
#include <new>

extern "C" int vfx_load_from_file(AudioBuffer *buffer, void *hFile, uint32_t bytes) {
    if (!buffer || !hFile)
        return 0;
    if (bytes == 0)
        return 1;
    // Read from disc before locking the audio mixer so slow CD/GD-ROM I/O never stalls PCM playback.
    std::unique_ptr<unsigned char[]> tmp(new (std::nothrow) unsigned char[bytes]);
    if (!tmp)
        return 0;
    uint32_t bytesRead = 0;
    if (!gex_cdio_read(hFile, tmp.get(), bytes, &bytesRead))
        return 0;
    return audio_upload(buffer, 0, tmp.get(), bytes, true) == 0;
}

// --- vfx_play ---
extern "C" {

void VFX_QueueToLoad(int slot);
void voice_play_noop_hook(int voiceEffectId);

extern int gIsVFXPlaying;
int VFX_Play(int voiceEffectId) {
    int slot;
    if (VFX_VoiceFinished() &&
        (gAudioActiveVoiceEffectIds[0] == voiceEffectId || gAudioActiveVoiceEffectIds[1] == voiceEffectId)) {
        slot = gAudioActiveVoiceEffectIds[1] == voiceEffectId;
        VFX_QueueToLoad(slot);
        gAudioActiveVoiceEffectIds[slot] = 0;
        gVfxVoiceEffectSlotIndex = slot;
        gIsVFXPlaying = 0x5a;
        gAudioVoiceInnerCounter = 0;
        voice_play_noop_hook(voiceEffectId);
        return 1;
    }
    return 0;
}
}

// --- vfx_queue_to_load ---
extern "C" {

void VFX_QueueToLoad(int vfx) {
    if (auto *backend = gex::active_sound_engine()) {
        if (gAudioVoiceEffectsPlaybackEnabled && !gDemoShowing) {
            const int voice_id = gVFXTable[vfx];
            if (voice_id)
                backend->queue_voice(voice_id);
        }
        return;
    }
    const gex::AudioStreamGuard lock;
    if (gAudioVoiceEffectsPlaybackEnabled && !gDemoShowing && !gVoiceEffectRequestPending)
        gVoiceEffectRequestPending = gVFXTable[vfx];
}
}

// --- vfx_set_table_entry ---
extern "C" int VFX_SetTableEntry(void *reservedValue, int voiceEffectId, int tableIndex) {
    (void)reservedValue;
    gVFXTable[tableIndex] = voiceEffectId;
    return 1;
}

// --- vfx_update ---
extern "C" {

extern int gIsVFXPlaying;

int voice_poll_load_completion(void);
void VFX_Reset(void);
void VSIT_PlayVoiceSituation(int situation);
void voice_play_random_nonrepeating_clip(void);
void VFX_Update(void) {
    voice_poll_load_completion();
    VFX_VoiceFinished();
    if (gAudioVoiceEffectLoadPending || gIsVFXPlaying)
        return;
    if (gVfxForcedSituationPending) {
        VFX_Reset();
        VSIT_PlayVoiceSituation(gVfxForcedSituationId);
        voice_play_random_nonrepeating_clip();
    } else if (gAudioVoiceInnerCounter <= 0)
        voice_play_random_nonrepeating_clip();
    else if (!gVfxForcedSituationId)
        gAudioVoiceInnerCounter--;
}
}

// --- vfx_voice_finished ---
extern "C" {
extern "C" {
extern int gIsVFXPlaying;
}
extern "C" int VFX_VoiceFinished() {
    int playbackState = gIsVFXPlaying;
    if (playbackState != 0) {
        int isAudioPlaying = VFX_IsPlaying();
        playbackState = (isAudioPlaying == 0) ? 1 : 0;
    }
    gIsVFXPlaying = playbackState;
    return (playbackState == 0) ? 1 : 0;
}
}
