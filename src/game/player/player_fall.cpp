#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/game/object.h"

extern "C" {

unsigned int player_update_boundary_contact_and_get_previous(GXObject *);
int player_try_bounce_fall(GXObject *);

int player_try_airborne_action(GXObject *);

int air_to_side_crawl(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
void player_nudge_sideways_near_fall_contour(GXObject *);

void InitPlayerStopFall(GXObject *);
}

extern "C" void PlayerFall(GXObject *player) {
    int continueFall = 1;
    if (player_update_boundary_contact_and_get_previous(player) != 0 && player_try_bounce_fall(player) == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerStandJumpStart(player);
        return;
    }

    player_state_unknown(player);
    if (player_try_airborne_action(player) != 0)
        return;

    if (player->gob_work1 != 0 && --player->gob_work1 == 0) {
        player->gob_currentFrameGroup = 0x27;
        player->gob_currentFrameIndex = 3;
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    }

    if (player->gob_work0 != 0) {
        if (player->gob_yVel > 0x20000) {
            player->gob_work0 = 0;
            player->gob_work1 = 0;
            player->gob_currentFrameGroup = 0x27;
            player->gob_currentFrameIndex = 4;
            GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
        }
        if (player->gob_work0 == 0)
            continueFall = player_try_bounce_fall(player) == 0;
    } else {
        continueFall = player_try_bounce_fall(player) == 0;
    }
    if (continueFall) {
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
            if (player_apply_pending_vertical_impulse(player) == 0 && player_try_land_on_contour(player, 0) != 0)
                InitPlayerStopFall(player);
        }
    }
}
