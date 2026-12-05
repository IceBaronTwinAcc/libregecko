#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"

extern "C" {
void player_commit_pending_swallow(void);

void PlayerSwallow(GXObject *player) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_commit_pending_swallow();
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerStandJumpStart(player);
            return;
        }
        InitPlayerTailSlash(player);
        return;
    }
    int count = player->gob_work0 + 1;
    player->gob_work0 = count;
    if (count >= 3) {
        player->gob_work0 = 0;
        int frame = player->gob_currentFrameIndex + 1;
        player->gob_currentFrameIndex = frame;
        if (frame > 3) {
            player_commit_pending_swallow();
            if (player->gob_work3 != 0) {
                InitPlayerRun(player);
                return;
            }
            InitPlayerStand(reinterpret_cast<GXObject *>(player));
            return;
        }
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
        player_commit_pending_swallow();
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
    }
}
}
