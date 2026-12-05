#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"

#include "gex/game/globals.h"
#include "gex/engine/archive_file.h"
#include "gex/game/player_api.h"
#include <cstdint>

// --- voice_load_prerequisite_stub ---
extern "C" {
extern "C" unsigned int voice_load_prerequisite_stub(void) {
    return 1;
}
}

// --- voice_play_if_object_faces_nearby_player ---
extern "C" {

void voice_play_if_object_faces_nearby_player(GXObject *gob, int voice) {
    int dx;
    int dy;
    if (gPlayerObject) {
        dx = gob->gob_xpos - gPlayerObject->gob_xpos;
        if ((dx < 0 ? -dx : dx) < 0x3c0000) {
            dy = gob->gob_ypos - gPlayerObject->gob_ypos;
            if (dy > -0x280000 && dy < 0x280000) {
                if ((dx > 0 && !(gob->gob_flags & 0x80000000)) || (dx < 0 && (gob->gob_flags & 0x80000000)))
                    VFX_Play(voice);
            }
        }
    }
}
}

// --- voice_play_noop_hook ---
extern "C" {
extern "C" void voice_play_noop_hook(int) {}
}

// --- voice_play_random_nonrepeating_clip ---
extern "C" {

extern int gAudioRecentlyPlayedVoiceIds[2];

extern const char kStrAudioRuntimeBadVoiceIndex[];

int VFX_SetTableEntry(void *, int, int);
void assert_fail(const char *, ...);

void voice_play_random_nonrepeating_clip(void) {
    if (gAudioVoiceSituationHistoryCount == 0 || gLevelFileLoaded == 0)
        return;

    int tries = 32;
    int voiceEffectId;
    do {
        int clipIndex = gNumPlayingVoices - UTL_ReallyRandom(gAudioVoiceSituationHistoryCount) - 1;
        if (clipIndex < 0)
            clipIndex += 32;
        voiceEffectId = gVoiceQueueStorage[1 + clipIndex];
        gAudioCurrentVoiceResource = gVoiceQueueStorage[33 + clipIndex];
        --tries;
    } while ((voiceEffectId == gAudioRecentlyPlayedVoiceIds[0] || voiceEffectId == gAudioRecentlyPlayedVoiceIds[1]) &&
             tries != 0);

    if (voiceEffectId == 0) {
        assert_fail(kStrAudioRuntimeBadVoiceIndex);
        return;
    }
    VFX_SetTableEntry(gIDLDir, voiceEffectId, gVfxVoiceEffectSlotIndex);
    gAudioVoiceEffectLoadPending = 1;
    gAudioActiveVoiceEffectIds[gVfxVoiceEffectSlotIndex] = 0;
    gAudioRecentlyPlayedVoiceIds[gVfxVoiceEffectSlotIndex] = voiceEffectId;
}
}

// --- voice_poll_load_completion ---
extern "C" {

extern unsigned int voice_load_prerequisite_stub(void);
}

extern "C" int voice_poll_load_completion(void) {
    if (gAudioVoiceEffectLoadPending != 0) {
        if (voice_load_prerequisite_stub() == 0)
            return 0;
        int loadedVoiceValue = gAudioCurrentVoiceResource;
        int voiceSlot = gVfxVoiceEffectSlotIndex;
        gAudioVoiceEffectLoadPending = 0;
        int loadedVoiceCounter = gAudioLoadedVoiceCount;
        gAudioActiveVoiceEffectIds[voiceSlot] = loadedVoiceValue;
        voiceSlot ^= 1;
        int isSynchronized = gVfxForcedSituationPending;
        gAudioVoiceInnerCounter = loadedVoiceCounter;
        gVfxVoiceEffectSlotIndex = voiceSlot;
        if (isSynchronized != 0) {
            if (VSIT_ForcedVoiceSituationReady() != 0) {
                gVfxForcedSituationPending = 0;
            }
        }
    }
    return 1;
}
