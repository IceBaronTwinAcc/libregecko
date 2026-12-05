#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
extern "C" {

extern "C" {
extern const char kStrObjectRuntimeEventHit45Down[];
}

extern "C" int script_event_hit_45_down(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x9000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventHit45Down);
        }
        return 1;
    }
    return 0;
}
}
