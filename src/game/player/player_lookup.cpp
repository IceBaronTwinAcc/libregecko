#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {

void PlayerLookup(GXObject *player) {
    if (gPlayerDamageAnimationState == 0) {
        gPlayerDamageAnimationState = 1;
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] == 0) {
            InitPlayerStand(reinterpret_cast<GXObject *>(player));
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0) {
            InitPlayerTailSlash(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerStandJumpStart(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
            if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
                InitPlayerFall(reinterpret_cast<GXObject *>(player));
                return;
            }
        } else {
            InitPlayerTongueUp(reinterpret_cast<GXObject *>(player));
            return;
        }
    }
    if (player->gob_work0 == 3) {
        player->gob_currentFrameIndex = 1;
    } else {
        player->gob_work0 = player->gob_work0 + 1;
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
}
}
