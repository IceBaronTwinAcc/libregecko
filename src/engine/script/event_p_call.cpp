#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

extern "C" char kStrObjectRuntimeEventPCall[];

extern "C" int script_event_call(GXObject *object) {
    if ((object->gob_flags & 0x20000000) != 0) {
        if (1 < gDebugVar) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventPCall);
        }
        return 1;
    }
    return 0;
}
