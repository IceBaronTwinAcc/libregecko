#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
extern "C" {
extern "C" void InitPlayerRunJump(void *);

extern "C" void PlayerRunJumpStart(GXObject *player) {
    if (player->gob_work0 != 0) {
        player->gob_work0 = player->gob_work0 - 1;
    } else {
        player->gob_work0 = 0;
        player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
        if (player->gob_currentFrameIndex == 2) {
            InitPlayerRunJump((void *)player);
            return;
        }
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>((void *)player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>((void *)player));
    if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>((void *)player)) == 0) {
        InitPlayerRunJump((void *)player);
    }
}
}
