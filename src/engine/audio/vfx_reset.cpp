#include "gex/engine/audio_api.h"

extern "C" void VFX_Reset(void) {
    gAudioVoiceSituationHistoryCount = 0;
    gAudioVoiceInnerCounter = 0;
    gAudioActiveVoiceEffectIds[1] = 0;
    gAudioActiveVoiceEffectIds[0] = 0;
    gVfxVoiceEffectSlotIndex = 0;
    if (auto *backend = gex::active_sound_engine())
        backend->reset_voice();
}
