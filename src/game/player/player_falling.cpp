#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"

extern "C" {

unsigned int player_update_boundary_contact_and_get_previous(GXObject *);

int player_try_airborne_action(GXObject *);
int player_try_bounce_fall(GXObject *);

int air_to_side_crawl(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
void player_nudge_sideways_near_fall_contour(GXObject *);

void InitPlayerStopFall(GXObject *);
void InitPlayerStopFalling(GXObject *);

void PlayerFalling(GXObject *player) {
    if (player_update_boundary_contact_and_get_previous(player) != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerStandJumpStart(player);
        return;
    }
    if ((player->gob_work1 = static_cast<volatile int32_t &>(player->gob_work1) - 1) == 0)
        VFX_Play(13);
    player_state_unknown(player);
    if (player_try_airborne_action(player) == 0) {
        int canFall;
        if (player_try_bounce_fall(player) != 0)
            canFall = 0;
        else
            canFall = 1;
        if (canFall) {
            player->gob_work0 += 0x5556;
            if (player->gob_work0 >= 0x10000) {
                player->gob_work0 -= 0x10000;
                ++player->gob_currentFrameIndex;
            }
            player_apply_horizontal_input_in_air(player, 0x10000);
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
            gPlayerTileCollisionContactCount = 0;
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
            if (air_to_side_crawl(player) == 0) {
                player_update_vertical_motion(player);
                if (player->gob_yVel < 0 && PlayerBreakSomething(player) != 0)
                    player->gob_yVel = 0;
                gPlayerAirVelocity = 0;
                TILES_CheckYTileClid(gBlockAnims, player, player_record_airborne_motion_and_clear_speed);
                player_nudge_sideways_near_fall_contour(player);
                player_spawn_splash_on_boundary_crossing(player);
                if (player_apply_pending_vertical_impulse(player) == 0) {
                    if (player_try_land_on_contour(player, 0) != 0) {
                        if (player->gob_work1 >= 0) {
                            InitPlayerStopFall(player);
                            return;
                        }
                        InitPlayerStopFalling(player);
                    }
                }
            }
        }
    }
}
}
