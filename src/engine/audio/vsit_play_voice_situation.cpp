#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
extern "C" {

extern char kStrAudioRuntimeVoiceSituationOutRange[];
extern char kStrAudioRuntimeVoicefxOutRange[];
}
extern "C" void VSIT_PlayVoiceSituation(int voiceSituationId) {
    int voiceSetIndex;
    const unsigned short *voiceEffectPtr;
    unsigned short voiceEffectId;
    if ((gVfxForcedSituationPending == 0) || (voiceSituationId == gVfxForcedSituationId)) {
        voiceSetIndex = gCurrentVoiceSituationSet;
        if (voiceSetIndex == 0)
            voiceSetIndex = voiceSituationId;
        if ((voiceSetIndex <= 0) || (voiceSetIndex >= 0x77)) {
            assert_fail(kStrAudioRuntimeVoiceSituationOutRange, voiceSetIndex);
        } else {
            voiceEffectPtr = gAudioVoiceSituationSequences[voiceSetIndex];
            if ((voiceEffectPtr != 0) && (*voiceEffectPtr != 0)) {
                do {
                    voiceEffectId = *voiceEffectPtr;
                    if ((voiceEffectId < 0x30) || (voiceEffectId >= 0x204)) {
                        assert_fail(kStrAudioRuntimeVoicefxOutRange, (unsigned int)voiceEffectId);
                    } else {
                        VSIT_MarkForPlay((unsigned int)voiceEffectId, voiceSituationId);
                    }
                    voiceEffectPtr++;
                } while (*voiceEffectPtr != 0);
            }
        }
    }
}
