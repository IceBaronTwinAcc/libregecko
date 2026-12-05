#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
extern "C" {

int abs(int);
void level_start_door_init(GXObject *gob) {
    int dist;
    if (gScriptObiIntroduceAllImmediateStateFlag) {
        if (gob->gob_work7 == gLevelStartDoorId) {
            gCameraTargetXPosition = gob->gob_xpos;
            gCameraTargetYPosition = gob->gob_ypos;
            gob->gob_ypos += 0x200000;
            gCameraStartXPosition = gob->gob_xpos;
            gCameraStartYPosition = gob->gob_ypos;
            gPlayerLevelEntryMode = 0;
            dist = GetGlueDist(gBlockAnims, gob);
            if (abs(dist) < 0x5a0000)
                gCameraStartYPosition += dist;
        }
        GOB_RemoveMapObject(reinterpret_cast<GXObject *>(gob));
    } else {
        if (gob->gob_work7 == gPlayerPreviousStartDoorId) {
            gPlayerPreviousStartDoorId = -2;
            gob->gob_work4 = 1;
        }
        DefInit(reinterpret_cast<GXObject *>(gob), 0);
    }
}
}
