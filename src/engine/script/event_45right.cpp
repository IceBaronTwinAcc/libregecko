#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

extern "C" char kStrObjectRuntimeEvent45Right[];

extern "C" int script_event_hit_45_right(GXObject *object) {
    if ((object->gob_flags & 0x1f000000) == 0x0e000000) {
        if (1 < gDebugVar) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEvent45Right);
        }
        return 1;
    }
    return 0;
}
