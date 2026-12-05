#include "gex/game/gob.h"
#include "gex/game/player_api.h"
extern "C" {
extern "C" void PlayerFalling(void **);
extern "C" void InitPlayerFalling(void **player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player_init_falling_motion(reinterpret_cast<GXObject *>(player));
    PlayerFalling(player);
}
}
