#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {

extern void PlayerJumpSwallow(GXObject *);
void InitPlayerJumpSwallow(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x13;
    player->gob_currentFrameGroup = 0x3a;
    player_process_caught_object();
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    PlayerJumpSwallow(player);
}
}
