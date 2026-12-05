#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {
void PlayerSetXAccl(GXObject *, int);
void InitPlayerJumpTailWhack(GXObject *);

void PlayerTailSlash(GXObject *player) {
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerStandJumpStart(player);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerTongueLash(player);
        return;
    }
    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    int32_t counter = static_cast<int32_t>(player->gob_work0) + 1;
    player->gob_work0 = counter;
    if (counter >= 1) {
        player->gob_work0 = 0;
        counter = static_cast<int32_t>(player->gob_currentFrameIndex) + 1;
        player->gob_currentFrameIndex = counter;
        if (counter > 10) {
            if (player->gob_work3 != 0) {
                InitPlayerRun(player);
                return;
            }
            InitPlayerStand(reinterpret_cast<GXObject *>(player));
            return;
        }
        PlayerBreakSomething(player);
    }
    PlayerSetXAccl(player, 0x8000);
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
    int landingResult = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (landingResult == 0) {
        if ((int)player->gob_currentFrameIndex > 2) {
            InitPlayerFall(reinterpret_cast<GXObject *>(player));
            return;
        }
        InitPlayerJumpTailWhack(player);
    }
}
}
