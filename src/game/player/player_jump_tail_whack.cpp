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

int player_record_airborne_motion_and_clear_speed(GXObject *, unsigned char *);
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

void PlayerJumpTailWhack(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] &&
        !reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
        InitPlayerJumpTongueLash(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] &&
        !reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] &&
        player_update_boundary_contact_and_get_previous(player)) {
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
        return;
    }
    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    player_state_unknown(player);
    if (!player_try_air_to_face_crawl(reinterpret_cast<GXObject *>(player)) &&
        !player_try_air_tongue_lash(reinterpret_cast<GXObject *>(player))) {
        int canContinue = !player_try_bounce_fall(player);
        if (canContinue) {
            if (++player->gob_work0 >= 2) {
                player->gob_work0 = 0;
                if (player->gob_currentFrameIndex == 4) {
                    InitPlayerFall(reinterpret_cast<GXObject *>(player));
                    return;
                }
                ++player->gob_currentFrameIndex;
                GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
                PlayerBreakSomething(player);
            }
            player_apply_horizontal_input_in_air(player, 0x10000);
            player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
            gPlayerTileCollisionContactCount = 0;
            player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
            player_update_vertical_motion(player);
            TILES_CheckYTileClid(gBlockAnims, player, player_record_airborne_motion_and_clear_speed);
            player_spawn_splash_on_boundary_crossing(player);
            if (!player_apply_pending_vertical_impulse(player) && player_try_land_on_contour(player, 0)) {
                PlayerStartTailSlashImpl(player);
            }
        }
    }
}
}
