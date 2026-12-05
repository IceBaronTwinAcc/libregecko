#include "gex/game/input_api.h"
#include "gex/game/player_api.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"
extern "C" {

extern "C" void InitPlayerTongueUp(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x27;
    player->gob_currentFrameGroup = 0x37;
    player->gob_currentFrameIndex = 2;
    player->gob_work0 = 0;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0 &&
        gPlayerPlayerMotionLevelUpdatesPointer == 0) {
        player->gob_work1 = 0;
    } else {
        player->gob_work1 = 1;
    }
    player->gob_work2 = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    PlayerTongueUp(player);
}
}
