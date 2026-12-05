#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" void PlayerRunSkid(void **);

extern "C" void InitPlayerRunSkid(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
    player->gob_state = static_cast<int32_t>(0x18);
    player->gob_currentFrameGroup = static_cast<int32_t>(0x32);
    player->gob_currentFrameIndex = static_cast<int32_t>(0);
    player->gob_work0 = static_cast<int32_t>(0);
    player->gob_xAccl = static_cast<int32_t>(0);
    player->gob_work1 = static_cast<int32_t>(((0 < (int)player->gob_xVel) - ((int)player->gob_xVel < 0)));
    PlayerRunSkid(reinterpret_cast<void **>(player));
}
