#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/game/object.h"

extern "C" {

void InitPlayerStopFall(GXObject *);

int air_to_side_crawl(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

void PlayerFaceCrawlToAir(GXObject *gob) {
    gob->gob_xVel = gob->gob_work4;
    gob->gob_yVel = gob->gob_work5;
    player_state_unknown(gob);
    if (++gob->gob_work0 >= 1) {
        if (gob->gob_currentFrameIndex == 2) {
            gob->gob_ypos += 0x200000;
            gob->gob_oldContourDist = gPlayerSideJumpVelocity = 0xffe00000;
            InitPlayerFalling(reinterpret_cast<void **>(gob));
            return;
        }
        gob->gob_work0 = 0;
        gob->gob_currentFrameIndex++;
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(gob));
    }
    player_apply_horizontal_input_in_air(gob, 0x10000);
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(gob));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gob));
    if (!air_to_side_crawl(gob)) {
        player_update_vertical_motion(gob);
        TILES_CheckYTileClid(gBlockAnims, gob, player_record_airborne_motion_and_clear_speed);
        player_spawn_splash_on_boundary_crossing(gob);
        if (player_apply_pending_vertical_impulse(gob)) {
            gob->gob_ypos += 0x200000;
            return;
        }
        if (player_try_land_on_contour(gob, 0x200000)) {
            gob->gob_ypos += 0x200000;
            gob->gob_oldContourDist = gPlayerSideJumpVelocity = 0xffe00000;
            InitPlayerStopFall(gob);
        }
    }
}
}
