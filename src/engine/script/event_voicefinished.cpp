#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

extern "C" const char kStrObjectRuntimeEventVoicefinished[];

extern "C" int script_event_voice_finished(GXObject *object) {
    if (VFX_VoiceFinished() != 0) {
        if (1 < gDebugVar) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventVoicefinished);
        }
        return 1;
    }
    return 0;
}
