#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/game/object.h"

extern "C" {

int player_has_overhead_collision(GXObject *);

void InitPlayerDuckTongueLash(GXObject *);
void InitPlayerDuckUnspin(GXObject *);

void PlayerDuckSpinAround(GXObject *player) {
    int hasOverheadCollision = player_has_overhead_collision(player);
    if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(player)) == 0) {
        InitPlayerFall(reinterpret_cast<GXObject *>(player));
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        player->gob_angle = 0;
        InitPlayerDuckTongueLash(player);
        return;
    }
    if (hasOverheadCollision == 0 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        player->gob_angle = 0;
        InitPlayerStandJumpStart(player);
        return;
    }
    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] == 0)
        player->gob_work3 = 1;

    player->gob_work0 += 0x10000;
    if (player->gob_work0 >= 0x10000) {
        player->gob_work0 -= 0x10000;
        ++player->gob_currentFrameIndex;
        if (player->gob_currentFrameIndex > 8) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] != 0 && player->gob_work3 != 0) {
                player->gob_currentFrameIndex = 3;
                player->gob_work3 = 0;
                gPlayerVoicePlaybackDelay = 0x67;
            } else {
                player->gob_angle = 0;
                InitPlayerDuckUnspin(player);
                return;
            }
        } else {
            PlayerBreakSomething(player);
        }
    }
    player_update_horizontal_motion(reinterpret_cast<GXObject *>(player));
    player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(player));
}
}
