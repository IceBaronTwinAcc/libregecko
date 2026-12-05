#include "gex/game/collision_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/object.h"
extern "C" {
extern void InitPlayerDuck(GXObject *);

void PlayerUnDucking(GXObject *player) {
    int drawSucceeded;

    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerStandJumpStart(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0) {
        InitPlayerDuck(player);
        return;
    }
    drawSucceeded = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (drawSucceeded == 0) {
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
        return;
    }
    player->gob_work0 = static_cast<int32_t>(((int)player->gob_work0 + 1));
    if ((int)player->gob_work0 >= 4) {
        InitPlayerStand(reinterpret_cast<GXObject *>(player));
        return;
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>((void *)player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
}
}
