#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {
void InitPlayerRunJumpStart(GXObject *gex);
int player_update_walk_run_motion(GXObject *gex, int speed);
void PlayerRun(GXObject *gex) {
    if (!gPlayerDamageRecoveryState && !gGameInitializationState) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
            InitPlayerRunJumpStart(gex);
            return;
        }
        if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
                InitPlayerTailSlash(gex);
                return;
            }
        } else {
            InitPlayerTongueLash(gex);
            return;
        }
    }
    gex->gob_work1 -= gex->gob_xVel < 0 ? -gex->gob_xVel : gex->gob_xVel;
    if (gex->gob_work1 < 0) {
        gex->gob_currentFrameIndex++;
        gex->gob_work1 += 0xb0000;
        if (gex->gob_work1 < 0)
            gex->gob_work1 = 0;
    }
    gex->gob_work0 = 0;
    player_update_walk_run_motion(gex, 0x8000);
}
}