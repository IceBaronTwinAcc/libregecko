#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {
int player_has_overhead_collision(GXObject *);
void InitPlayerDuckTongueLash(GXObject *);
void InitPlayerDuckSpinAround(GXObject *);

void PlayerDuckSpin(GXObject *player) {
    int hasOverheadCollision = player_has_overhead_collision(player);
    int hasLandingSurface = draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player));
    if (hasLandingSurface == 0) {
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerDuckTongueLash(player);
        return;
    }
    if (hasOverheadCollision == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        InitPlayerStandJumpStart(player);
        return;
    }
    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    int val = player->gob_work0 + 0x8000;
    player->gob_work0 = val;
    if (val >= 0x10000) {
        player->gob_work0 = val - 0x10000;
        int frame = player->gob_currentFrameIndex + 1;
        player->gob_currentFrameIndex = frame;
        if (frame > 1) {
            InitPlayerDuckSpinAround(player);
            return;
        }
        PlayerBreakSomething(player);
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
}
}
