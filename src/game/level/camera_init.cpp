#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
typedef struct GexTileStruct GexTileStruct;
extern "C" {

void CameraInit(GXObject *gob) {
    int glueDistance;
    if (gScriptObiIntroduceAllImmediateStateFlag) {
        gObjectFadeRemovalPending = 0;
        if (gob->gob_work7 == gLevelStartDoorId) {
            gCameraTargetXPosition = gob->gob_xpos;
            gCameraTargetYPosition = gob->gob_ypos;
            gob->gob_ypos += 0x200000;
            gCameraStartXPosition = gob->gob_xpos;
            gCameraStartYPosition = gob->gob_ypos;
            gPlayerLevelEntryMode = 1;
            glueDistance = GetGlueDist(gBlockAnims, gob);
            if ((glueDistance < 0 ? -glueDistance : glueDistance) < 0x5a0000)
                gCameraStartYPosition += glueDistance;
        }
        GOB_RemoveMapObject(reinterpret_cast<GXObject *>(gob));
    } else if (gLevelStartDoorFlags[gTransitionLevelId] == gob->gob_work7) {
        if (gCameraStartXPosition >= 0 && gPlayerLevelEntryMode == 1 && gLevelM1EnterLevelStateFlagSlot2) {
            gob->gob_work1 = 0;
            gob->gob_work2 = 0;
            gob->gob_currentFrameIndex = 0;
            gob->gob_currentFrameGroup = 0;
            gob->gob_work0 = 1;
        } else {
            gob->gob_work0 = 3;
            gob->gob_currentFrameIndex = 0;
            gob->gob_currentFrameGroup = 2;
        }
    } else {
        VSIT_PlayVoiceSituation(0x4a);
    }
}
}
#include "gex/engine/unaligned.h"
