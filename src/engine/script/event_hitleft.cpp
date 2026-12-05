#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
extern "C" {

extern const char kStrObjectRuntimeEventHitleft[];

int script_event_hit_left(GXObject *object);
}

int script_event_hit_left(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x1000000) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventHitleft);
        }
        return 1;
    }
    return 0;
}
