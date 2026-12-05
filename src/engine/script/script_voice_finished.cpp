#include "gex/engine/audio_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/script_native.h"
extern "C" {
extern "C" unsigned char *SCRIPT_VoiceFinished(unsigned char *script, void *script_object) {
    gScriptWorkRegister = VFX_VoiceFinished();
    return script;
}
}
