#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {

extern "C" void PlayerBounceRise(GXObject *);

extern "C" void PlayerLaunchTailBounce(GXObject *player) {
    int collisionResult;
    if (player_initialization_state != 0) {
        collisionResult = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
        if (collisionResult != 0)
            return;
    }
    gPlayerPlayerFaceActionsDamageStateFlagSlot3 = 0;
    player->gob_state = 0x54;
    PlayerBounceRise(player);
}
}
