#include "gex/game/player_api.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {

extern "C" void PlayerSwallow(GXObject *);

extern "C" void InitPlayerSwallow(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_xVel = 0;
    player->gob_state = 0x26;
    player->gob_currentFrameGroup = 0x35;
    player->gob_xAccl = 0;
    player_process_caught_object();
    PlayerSwallow(player);
}
}
