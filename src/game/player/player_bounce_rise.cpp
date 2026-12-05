#include "gex/game/object_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"

extern "C" {

int player_try_airborne_action(GXObject *);
int air_to_side_crawl(GXObject *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
void PlayerBounceRise(GXObject *gob) {
    int result;
    if (gob->gob_yVel > -0xe0000) {
        gob->gob_currentFrameIndex = 0xa;
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(gob));
    }
    if (gob->gob_yVel > -0x90000) {
        gob->gob_currentFrameIndex = 0;
        GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(gob));
    }
    if (gob->gob_work0 != 0) {
        gob->gob_work0--;
        gob->gob_yVel = gob->gob_work1;
    }
    result = player_try_airborne_action(gob);
    if (!result) {
        if (gob->gob_yVel > 0x20000) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03]) {
                InitPlayerBounceFall(gob);
                return;
            }
            InitPlayerFall(reinterpret_cast<GXObject *>(gob));
            return;
        }
        player_apply_horizontal_input_in_air(gob, 0x10000);
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(gob));
        gPlayerTileCollisionContactCount = 0;
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gob));
        result = air_to_side_crawl(gob);
        if (!result) {
            player_update_vertical_motion(gob);
            TILES_CheckYTileClid(gBlockAnims, gob, player_record_airborne_motion_and_clear_speed);
            player_spawn_splash_on_boundary_crossing(gob);
            result = player_try_land_on_contour(gob, 0);
            if (result) {
                InitPlayerStand(reinterpret_cast<GXObject *>(gob));
            }
        }
    }
}
}
