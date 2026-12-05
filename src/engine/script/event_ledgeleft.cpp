#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

extern "C" char kStrObjectRuntimeEventLedgeleft[];

extern "C" int script_event_ledge_left(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x5000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventLedgeleft);
        }
        return 1;
    }
    return 0;
}
