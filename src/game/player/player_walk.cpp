#include "gex/engine/level_api.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {

void InitPlayerSlide45(GXObject *);
void InitPlayerTurn(GXObject *);
int player_update_walk_run_motion(GXObject *, int);
int abs(int);
}

extern "C" void PlayerWalk(GXObject *player) {
    GXObject *support;
    unsigned int attributes =
        gTileAttributeTable[(M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos, player->gob_ypos)) * 8];

    if (gPlayerDamageRecoveryState == 0 && gGameInitializationState == 0) {
        support = player->rider();
        if ((support == 0 && (attributes & 0x0c000000u)) || (support != 0 && (support->gob_work7 & 0x600))) {
            InitPlayerSlide45(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] && (player->gob_flags & 0x80000000u)) {
            InitPlayerTurn(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] && !(player->gob_flags & 0x80000000u)) {
            InitPlayerTurn(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
            InitPlayerTailSlash(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
            InitPlayerStandJumpStart(player);
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
            InitPlayerTongueLash(player);
            return;
        }
    }

    player->gob_work1 -= abs(player->gob_xVel);
    if (player->gob_work1 < 0) {
        ++player->gob_currentFrameIndex;
        player->gob_work1 += 0x90000;
        if (player->gob_work1 < 0)
            player->gob_work1 = 0;
    }
    player_update_walk_run_motion(player, 0x3000);
}