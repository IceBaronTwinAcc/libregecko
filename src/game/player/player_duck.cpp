#include "gex/game/collision_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/object.h"

extern "C" {
extern int player_has_overhead_collision(GXObject *);
extern void InitPlayerDuckTongueLash(GXObject *);

void PlayerDuck(GXObject *player) {
    int overheadBlocked;
    int animationDrawn;

    overheadBlocked = player_has_overhead_collision(player);
    if (overheadBlocked == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        InitPlayerStandJumpStart(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0) {
        InitPlayerDuckSpin(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        animationDrawn = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
        if (animationDrawn == 0) {
            InitPlayerFall(reinterpret_cast<GXObject *>(player));
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0) {
            player->gob_flags &= 0x7fffffffU;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0) {
            player->gob_flags |= 0x80000000U;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] == 0 && overheadBlocked == 0) {
            InitPlayerUnDucking(player);
        }
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
        return;
    }
    InitPlayerDuckTongueLash(player);
}
}
