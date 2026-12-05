#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
extern "C" {

void PlayerRunSkidStop(GXObject *player) {
    player->gob_work0 = static_cast<int32_t>(((int)player->gob_work0 + 1));
    if ((int)player->gob_work0 >= 2) {
        player->gob_work0 = static_cast<int32_t>(0x0);
        if ((int)player->gob_currentFrameIndex == 5) {
            InitPlayerStand(reinterpret_cast<GXObject *>((void *)player));
            return;
        }
        player->gob_currentFrameIndex = static_cast<int32_t>(((int)player->gob_currentFrameIndex + 1));
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>((void *)player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
    if (player_try_ground_action(reinterpret_cast<GXObject *>((void *)player)) == 0) {
        if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>((void *)player)) == 0) {
            InitPlayerFall(reinterpret_cast<GXObject *>((void *)player));
        }
    }
}
}
