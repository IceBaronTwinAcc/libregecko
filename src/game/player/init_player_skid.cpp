#include "gex/game/gob.h"
#include "gex/game/player_api.h"
extern "C" {
extern "C" void InitPlayerSkid(void **player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    PlayerSkid(player);
}
}
