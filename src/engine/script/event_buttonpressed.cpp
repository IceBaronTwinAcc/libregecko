#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/input_api.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
extern "C" {

extern const char kStrObjectRuntimeEventButtonpressed[];
}

extern "C" int script_event_button_pressed(GXObject *object) {
    if (gCurrentLevelIndex != 0x44 && (gInputControllers.held[0x02] != '\0' || gInputControllers.held[0x03] != '\0' ||
                                       gInputControllers.held[0x00] != '\0' || gInputControllers.held[0x01] != '\0' ||
                                       gInputControllers.held[0x06] != '\0' || gInputControllers.held[0x05] != '\0' ||
                                       gInputControllers.held[0x04] != '\0')) {
        if (1 < gDebugVar) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventButtonpressed);
        }
        return 1;
    }
    return 0;
}
