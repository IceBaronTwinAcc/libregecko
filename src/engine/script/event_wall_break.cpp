#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
extern "C" {

extern const char kStrObjectRuntimeEventWallBreak[];

extern "C" int script_event_wall_break(GXObject *object) {
    if ((object->gob_flags2 & 0x800000u) != 0) {
        if (gDebugVar > 1) {
            TracePrintf_Debug((char *)kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug((char *)kStrObjectRuntimeEventWallBreak);
        }
        object->gob_flags2 &= 0xff7fffffu;
        return 1;
    }
    return 0;
}
}
