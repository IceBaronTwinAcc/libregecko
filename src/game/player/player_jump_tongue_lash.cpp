#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

unsigned int player_update_boundary_contact_and_get_previous(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
void player_commit_pending_swallow(void);
void player_state_tongue_lash(GXObject *);
void player_clear_tongue_lash_flag(void);
int player_try_air_tail_whack(GXObject *);

unsigned int player_try_bounce_fall(GXObject *);

void InitPlayerJumpSwallow(GXObject *);
void InitPlayerJumpTailWhack(GXObject *);
void InitPlayerStopFall(GXObject *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
}
extern "C" void PlayerJumpTongueLash(GXObject *player) {
    int stateTransitionSucceeded;
    if (((reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0) ||
         ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) &&
          (player_update_boundary_contact_and_get_previous(player) != 0))) &&
        (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0)) {
        player_clear_tongue_lash_flag();
        if (current_rider_object != 0) {
            InitPlayerJumpSwallow(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0)
            InitPlayerFall(reinterpret_cast<GXObject *>(player));
        InitPlayerJumpTailWhack(player);
        return;
    }
    player_state_unknown(player);
    stateTransitionSucceeded = player_try_air_to_face_crawl(reinterpret_cast<GXObject *>(player));
    if ((stateTransitionSucceeded == 0) && ((stateTransitionSucceeded = player_try_air_tail_whack(player)) == 0)) {
        stateTransitionSucceeded = player_try_bounce_fall(player) == 0;
        if (stateTransitionSucceeded != 0) {
            ++player->gob_work0;
            if (player->gob_work0 >= 2) {
                player->gob_work0 = 0;
                if (player->gob_currentFrameIndex == 4) {
                    player_clear_tongue_lash_flag();
                    if (current_rider_object != 0)
                        InitPlayerJumpSwallow(player);
                    else
                        InitPlayerFall(reinterpret_cast<GXObject *>(player));
                    return;
                }
                ++player->gob_currentFrameIndex;
                GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
                player_state_tongue_lash(player);
            }
            player_apply_horizontal_input_in_air(player, 0x10000);
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
            gPlayerTileCollisionContactCount = 0;
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
            player_update_vertical_motion(player);
            TILES_CheckYTileClid(gBlockAnims, player, player_record_airborne_motion_and_clear_speed);
            player_spawn_splash_on_boundary_crossing(player);
            stateTransitionSucceeded = player_apply_pending_vertical_impulse(player);
            if (stateTransitionSucceeded != 0) {
                if (current_rider_object != 0) {
                    player_process_caught_object();
                    player_commit_pending_swallow();
                    player_position_caught_object_at_mouth(player);
                    return;
                }
            } else {
                stateTransitionSucceeded = player_try_land_on_contour(player, 0);
                if (stateTransitionSucceeded != 0) {
                    if (current_rider_object != 0) {
                        player_process_caught_object();
                        player_commit_pending_swallow();
                    }
                    InitPlayerStopFall(player);
                }
            }
        }
    }
    player_position_caught_object_at_mouth(player);
}
