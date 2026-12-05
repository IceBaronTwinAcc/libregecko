#include "gex/game/collision_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/object.h"

extern "C" {

void PlayerStopFall(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        if (player->gob_work0 != 0) {
            player->gob_work0 = player->gob_work0 - 1;
        } else {
            player->gob_work0 = 0;
            if (player->gob_currentFrameIndex == 6) {
                InitPlayerStand(reinterpret_cast<GXObject *>(player));
                return;
            }
            player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
        }
        player_update_horizontal_motion(reinterpret_cast<GXObject *>((void *)player));
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
        draw_character(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
        return;
    }
    InitPlayerWalk(player);
}
}
