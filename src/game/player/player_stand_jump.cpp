#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

int player_try_airborne_action(GXObject *);
int player_try_bounce_fall(GXObject *);
unsigned int player_update_boundary_contact_and_get_previous(GXObject *);

int air_to_side_crawl(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
void player_init_fall(GXObject *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

void InitPlayerStopFall(GXObject *);
void PlayerStandJump(GXObject *player) {
    int shouldContinue;
    player_state_unknown(player);
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x05] == 0 && player->gob_work2 == 0) {
        player->gob_work0 = 0;
    } else {
        if (player->gob_work0 != 0 || player->gob_work2 != 0) {
            if (player->gob_work0 != 0)
                --player->gob_work0;
            player->gob_yVel = player->gob_work1;
        }
    }
    if (player->gob_work2 != 0)
        --player->gob_work2;
    shouldContinue = !player_try_airborne_action(player);
    if (shouldContinue) {
        if (player->gob_work3 != 0)
            shouldContinue = !player_try_bounce_fall(player);
        else
            --player->gob_work3;
        if (shouldContinue) {
            if (player_update_boundary_contact_and_get_previous(player) != 0 &&
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
                InitPlayerStandJump(reinterpret_cast<void **>(player));
                return;
            }
            if ((player_update_boundary_contact_and_get_previous(player) ? -0x40000 : -0x20000) < player->gob_yVel) {
                InitPlayerFall(reinterpret_cast<GXObject *>(player));
                return;
            }
            player_apply_horizontal_input_in_air(player, 0x10000);
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
            gPlayerTileCollisionContactCount = 0;
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
            if (air_to_side_crawl(player) == 0) {
                player_update_vertical_motion(player);
                if (PlayerBreakSomething(player) != 0) {
                    player_record_airborne_motion_and_clear_speed(player, nullptr);
                    player_init_fall(player);
                    return;
                }
                TILES_CheckYTileClid(gBlockAnims, player, player_record_airborne_motion_and_clear_speed);
                player_spawn_splash_on_boundary_crossing(player);
                if (player_apply_pending_vertical_impulse(player) == 0 && player_try_land_on_contour(player, 0) != 0) {
                    InitPlayerStopFall(player);
                }
            }
        }
    }
}
}
