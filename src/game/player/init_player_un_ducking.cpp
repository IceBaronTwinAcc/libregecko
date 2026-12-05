#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {

extern "C" void PlayerUnDucking(GXObject *);
extern "C" void InitPlayerUnDucking(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0x24;
    player->gob_currentFrameGroup = 0x2C;
    player->gob_currentFrameIndex = 2;
    player->gob_work0 = 0;
    PlayerUnDucking(player);
}
}
