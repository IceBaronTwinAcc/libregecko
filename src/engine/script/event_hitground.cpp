#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

extern "C" char kStrObjectRuntimeEventHitground[];

extern "C" int script_event_hit_ground(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x4000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventHitground);
        }
        return 1;
    }
    return 0;
}
