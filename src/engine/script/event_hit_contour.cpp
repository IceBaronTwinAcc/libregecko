#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
extern "C" {

extern char kStrObjectRuntimeEventHitContour[];

int script_event_hit_contour(GXObject *gob) {
    if ((unsigned char)(gob->gob_flags2 >> 8) & 8) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, gob->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventHitContour);
        }
        gob->gob_flags2 &= ~0x800;
        return 1;
    }
    return 0;
}
}
