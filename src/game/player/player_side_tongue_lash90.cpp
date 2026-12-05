#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"
extern "C" {
int player_set_collision_edges_for_orientation(GXObject *);
void player_follow_moving_platform(GXObject *);
void player_clear_tongue_lash_flag(void);
void player_state_tongue_lash(GXObject *);
void InitPlayerSideSwallow(GXObject *);
void InitPlayerSideCrawl(GXObject *);
void InitPlayerSideJump(GXObject *);
void InitPlayerSideSpin(GXObject *);

void PlayerSideTongueLash90(GXObject *player) {
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 ||
         reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        player_clear_tongue_lash_flag();
        if (current_rider_object != 0) {
            InitPlayerSideSwallow(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
            InitPlayerSideJump(player);
            return;
        }
        InitPlayerSideSpin(player);
        return;
    }
    if (player_set_collision_edges_for_orientation(player) != 0) {
        player_follow_moving_platform(player);
        player->gob_work0 += 0x8000;
        if (player->gob_work0 >= 0x10000) {
            player->gob_work0 -= 0x10000;
            if (player->gob_work3 != 0 && player->gob_currentFrameIndex == 1)
                player->gob_currentFrameIndex = 7;
            else
                player->gob_currentFrameIndex = player->gob_currentFrameIndex + 1;
            if (player->gob_currentFrameIndex > 7) {
                player_clear_tongue_lash_flag();
                if (current_rider_object != 0) {
                    InitPlayerSideSwallow(player);
                    return;
                }
                InitPlayerSideCrawl(player);
                return;
            }
            player_state_tongue_lash(player);
        }
        player_position_caught_object_at_mouth(player);
    }
}
}
