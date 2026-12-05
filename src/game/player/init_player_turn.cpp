#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {

extern "C" void PlayerTurn(GXObject *);

extern "C" void InitPlayerTurn(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_xAccl = 0;
    player->gob_state = 0x1b;
    player->gob_currentFrameGroup = 0x2a;
    player->gob_work1 = 6;
    PlayerTurn(player);
}
}
