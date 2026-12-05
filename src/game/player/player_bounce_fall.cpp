#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {
void InitPlayerBounceUnFall(GXObject *);
int player_try_airborne_action(GXObject *);
int air_to_side_crawl(GXObject *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
void InitPlayerTailBounce(GXObject *);
void InitPlayerStopFall(GXObject *);

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
void PlayerBounceFall(GXObject *GexObject) {
    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] == 0)
        InitPlayerBounceUnFall(GexObject);
    if (GexObject->gob_yVel > 0x20000)
        GexObject->gob_currentFrameIndex = 1;
    if (GexObject->gob_yVel > 0x50000)
        GexObject->gob_currentFrameIndex = 2;
    int airborneActionResult = player_try_airborne_action(GexObject);
    if (!airborneActionResult) {
        player_apply_horizontal_input_in_air(GexObject, 0x10000);
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(GexObject));
        gPlayerTileCollisionContactCount = 0;
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(GexObject));
        airborneActionResult = air_to_side_crawl(GexObject);
        if (airborneActionResult == 0) {
            player_update_vertical_motion(GexObject);
            unsigned int brokeObject = PlayerBreakSomething(GexObject);
            TILES_CheckYTileClid(gBlockAnims, GexObject, player_record_airborne_motion_and_clear_speed);
            if (brokeObject != 0) {
                InitPlayerTailBounce(GexObject);
                return;
            }
            player_spawn_splash_on_boundary_crossing(GexObject);
            airborneActionResult = player_apply_pending_vertical_impulse(GexObject);
            if (airborneActionResult == 0) {
                airborneActionResult = player_try_land_on_contour(GexObject, 0);
                if (airborneActionResult != 0)
                    InitPlayerStopFall(GexObject);
            }
        }
    }
}
}
