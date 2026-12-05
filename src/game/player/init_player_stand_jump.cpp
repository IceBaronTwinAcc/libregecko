#include "gex/game/gob.h"
#include "gex/game/player_api.h"
extern "C" {
extern "C" void InitPlayerStandJump(void **player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player_start_standing_jump(reinterpret_cast<GXObject *>(player));
    PlayerStandJump(reinterpret_cast<GXObject *>(player));
}
}
