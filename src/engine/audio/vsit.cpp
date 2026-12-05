#include "gex/engine/audio_api.h"
// --- vsit_force_voice_situation ---
extern "C" {

// VC4 orders commutative operands/registers by internal symbol numbering,

void VSIT_ForceVoiceSituation(unsigned int voice) {
    unsigned int current = (volatile unsigned int &)gAudioActiveVoiceEffectIds;
    gVfxForcedSituationId = voice;
    if (current != voice)
        gVfxForcedSituationPending = 1;
}
}

// --- vsit_mark_for_play ---
extern "C" {

void VSIT_MarkForPlay(int voiceEffectId, int voiceSetId) {
    gVoiceQueueStorage[gNumPlayingVoices + 1] = voiceEffectId;
    gVoiceQueueStorage[32 + gNumPlayingVoices + 1] = voiceSetId;
    gNumPlayingVoices++;
    if (gNumPlayingVoices >= 0x20)
        gNumPlayingVoices = 0;
    if (gAudioVoiceSituationHistoryCount < 0x20)
        gAudioVoiceSituationHistoryCount++;
}
}

// --- vsit_unforce_voice_situation ---
extern "C" void VSIT_UnforceVoiceSituation(void) {
    gVfxForcedSituationId = 0;
    gVfxForcedSituationPending = 0;
}
