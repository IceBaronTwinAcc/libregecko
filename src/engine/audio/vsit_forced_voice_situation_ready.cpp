#include "gex/engine/audio_api.h"
extern "C" {

unsigned int VSIT_ForcedVoiceSituationReady(void) {
    return gAudioActiveVoiceEffectIds[0] == gVfxForcedSituationId;
}
}
