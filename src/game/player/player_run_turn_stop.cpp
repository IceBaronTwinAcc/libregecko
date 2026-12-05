#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/object.h"
extern "C" {

extern void PlayerRunTurnStop(GXObject *player) {
    int stateTransitionSucceeded;

    stateTransitionSucceeded = player_try_ground_action(reinterpret_cast<GXObject *>(player));
    if (stateTransitionSucceeded == 0) {
        player->gob_work0 = static_cast<int32_t>(((int)player->gob_work0 + 1));
        if ((int)player->gob_work0 >= 2) {
            player->gob_work0 = static_cast<int32_t>(0x0);
            if ((int)player->gob_currentFrameIndex == 2) {
                player->gob_flags ^= 0x80000000u;
                InitPlayerRun(player);
                return;
            }
            player->gob_currentFrameIndex = static_cast<int32_t>(((int)player->gob_currentFrameIndex + 1));
        }
        player_update_horizontal_motion(reinterpret_cast<GXObject *>((void *)player));
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
        stateTransitionSucceeded = draw_character(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
        if (stateTransitionSucceeded == 0) {
            InitPlayerFall(reinterpret_cast<GXObject *>((void *)player));
        }
    }
}
}
