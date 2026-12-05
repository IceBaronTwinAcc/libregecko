#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/game/object.h"
extern "C" {
void InitPlayerRunSkidding(GXObject *gex);

unsigned int player_set_stop_flag(void);
int player_set_stop_flag_tile_callback(GXObject *, unsigned char *);
int TILES_CheckOneXPoint(void *level, GXObject *gex, int (*hit)(GXObject *, unsigned char *), int offset);
void PlayerRunSkid(GXObject *gex) {
    unsigned int facingLeft;
    facingLeft = gex->gob_flags & 0x80000000;
    if ((facingLeft && reinterpret_cast<unsigned char *>(&gInputControllers)[0x01]) ||
        (!facingLeft && reinterpret_cast<unsigned char *>(&gInputControllers)[0x00])) {
        InitPlayerRun(gex);
        return;
    }
    if (player_try_ground_action(reinterpret_cast<GXObject *>(gex)))
        return;
    if (++gex->gob_work0 >= 2) {
        gex->gob_work0 = 0;
        if (++gex->gob_currentFrameIndex == 2) {
            InitPlayerRunSkidding(gex);
            return;
        }
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(gex));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gex));
    if (!draw_character(gBlockAnims, reinterpret_cast<GXObject *>(gex))) {
        InitPlayerFalling(reinterpret_cast<void **>(gex));
        return;
    }
    gPlayerHorizontalStopDetected = 0;
    TILES_CheckOneXPoint(gBlockAnims, gex, player_set_stop_flag_tile_callback, -0x180000);
    if (gPlayerHorizontalStopDetected)
        InitPlayerStand(reinterpret_cast<GXObject *>(gex));
}
}
