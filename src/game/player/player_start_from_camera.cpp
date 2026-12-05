#include "gex/game/player_api.h"
#include "gex/game/object.h"
extern "C" {
extern "C" void PlayerStartFromCamera(GXObject *player) {
    int32_t frameCount = player->gob_work0 + 1;
    player->gob_work0 = frameCount;
    if (frameCount > 0x2a)
        InitPlayerStand(reinterpret_cast<GXObject *>(reinterpret_cast<void **>(player)));
}
}
