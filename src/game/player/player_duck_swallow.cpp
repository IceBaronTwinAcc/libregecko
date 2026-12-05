#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"

extern "C" {
int player_has_overhead_collision(GXObject *);
void player_commit_pending_swallow(void);
void InitPlayerDuck(GXObject *);

void PlayerDuckSwallow(GXObject *player) {
    int hasOverheadCollision = player_has_overhead_collision(player);
    if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
        player_commit_pending_swallow();
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
        return;
    }
    if (((hasOverheadCollision == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_commit_pending_swallow();
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerStandJumpStart(player);
            return;
        }
        InitPlayerDuckSpin(player);
        return;
    }
    ++player->gob_work0;
    if (player->gob_work0 >= 3) {
        player->gob_work0 = 0;
        ++player->gob_currentFrameIndex;
        if (player->gob_currentFrameIndex > 3) {
            player_commit_pending_swallow();
            InitPlayerDuck(player);
            return;
        }
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
}
}
