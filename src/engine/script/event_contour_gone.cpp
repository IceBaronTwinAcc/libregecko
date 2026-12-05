#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/string_resources.h"
extern "C" {

extern char kStrObjectRuntimeEventContourGone[];

int script_event_contour_gone(GXObject *gob) {
    if ((unsigned char)(gob->gob_flags2 >> 8) & 0x10) {
        if (gDebugVar > 1) {
            TracePrintf_Debug(kStrObjectRuntimeObjectType, gob->gob_type);
            TracePrintf_Debug(kStrObjectRuntimeEventContourGone);
        }
        gob->gob_flags2 &= ~0x1000;
        return 1;
    }
    return 0;
}
}
