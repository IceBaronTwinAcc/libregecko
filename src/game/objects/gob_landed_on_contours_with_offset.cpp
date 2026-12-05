#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
extern "C" {

int abs(int);
extern const char kObjectGobLandedGlueDistanceTraceFormat[];

int GOB_LandedOnContoursWithOffset(void *level, GXObject *object) {
    int glueDist;
    int hasPlatformContact = object->gob_f110 != 0 && object->gob_f114 == 0;
    glueDist = GetGlueDist(level, object);
    if (gDebugVar > 2 && object == gPlayerObject)
        TracePrintf_Debug(reinterpret_cast<const char *>(kObjectGobLandedGlueDistanceTraceFormat), glueDist >> 16);
    if (abs(glueDist) < 0x100000 && (!hasPlatformContact || (object->gob_oldContourDist > 0 && glueDist <= 0))) {
        object->gob_oldContourDist = 0;
        object->gob_f110 = 0;
        object->gob_f114 = static_cast<int32_t>(-1);
        unsigned int newY = (unsigned int)object->gob_ypos + (unsigned int)glueDist;
        object->gob_ypos = static_cast<int32_t>(newY);
        object->gob_topEdge = static_cast<int32_t>(newY);
        return 1;
    }
    if (hasPlatformContact) {
        object->gob_topEdge = object->gob_ypos;
        object->gob_ypos = object->gob_yold;
        object->gob_oldContourDist = 0;
        return 1;
    }
    object->gob_oldContourDist = static_cast<int32_t>(glueDist);
    return 0;
}
}
