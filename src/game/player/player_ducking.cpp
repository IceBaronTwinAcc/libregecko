#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"

extern "C" {
void InitPlayerDuck(GXObject *player);
}

extern "C" void PlayerDucking(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerStandJumpStart(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] == 0) {
        InitPlayerStand(reinterpret_cast<GXObject *>(player));
        return;
    }
    if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
        return;
    }
    if (++player->gob_work0 >= 4) {
        InitPlayerDuck(player);
        return;
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
}
