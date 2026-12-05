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
void InitPlayerRunFall(GXObject *);
void InitPlayerRunJump(GXObject *);

int air_to_side_crawl(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

void InitPlayerRunStopFall(GXObject *);

void PlayerRunJump(GXObject *player) {
    player_state_unknown(player);
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x05]) {
        if (player->gob_work0) {
            --player->gob_work0;
            player->gob_yVel = player->gob_work1;
        }
    } else {
        player->gob_work0 = 0;
    }

    int proceed = !player_try_airborne_action(player);
    if (proceed) {
        if (player->gob_work3) {
            proceed = !player_try_bounce_fall(player);
        } else {
            --player->gob_work3;
        }
        if (proceed) {
            if (player->gob_yVel > (player_update_boundary_contact_and_get_previous(player) ? -0x40000 : -0x20000)) {
                InitPlayerRunFall(player);
                return;
            }
            if (player_update_boundary_contact_and_get_previous(player) &&
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
                InitPlayerRunJump(player);
                return;
            }
            player_apply_horizontal_input_in_air(player, 0x10000);
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
            gPlayerTileCollisionContactCount = 0;
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
            if (!air_to_side_crawl(player)) {
                player_update_vertical_motion(player);
                if (PlayerBreakSomething(player)) {
                    player_record_airborne_motion_and_clear_speed(player, nullptr);
                    InitPlayerRunFall(player);
                    return;
                }
                TILES_CheckYTileClid(gBlockAnims, player, player_record_airborne_motion_and_clear_speed);
                player_spawn_splash_on_boundary_crossing(player);
                if (!player_apply_pending_vertical_impulse(player)) {
                    if (player_try_land_on_contour(player, 0)) {
                        InitPlayerRunStopFall(player);
                    }
                }
            }
        }
    }
}
}
