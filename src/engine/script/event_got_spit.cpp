#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"

extern "C" char kStrObjectRuntimeEventGotSpit[];

extern "C" int script_event_got_spit(GXObject *object) {
    if ((object->gob_flags2 & 8) != 0) {
        if (1 < gDebugVar) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, object->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventGotSpit);
        }
        return 1;
    }
    return 0;
}
