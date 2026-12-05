#include "gex/engine/debug.h"
#include "gex/game/collision_api.h"
#include "gex/game/player.h"
#include "gex/game/player_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/types.h"
#include "gex/game/object.h"
extern "C" {
extern int gPlayerTurnTransitionState, kPlayerTurnFrameIndices[7];
extern char gPlayerTurnDebugMessage[];
void InitPlayerDucking(GXObject *);
void PlayerTurn(GXObject *gob) {
    int frameSequenceIndex;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        if (gob->gob_work1 >= 3)
            gob->gob_flags ^= 0x80000000UL;
        InitPlayerStandJumpStart(gob);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] != 0) {
        if (gob->gob_work1 >= 3)
            gob->gob_flags ^= 0x80000000UL;
        InitPlayerDucking(gob);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0) {
        if (gob->gob_work1 >= 3)
            gob->gob_flags ^= (u32)0x80000000UL;
        InitPlayerTailSlash(gob);
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] == 0) {
        gob->gob_work0 += 0x10000;
        if (gob->gob_work0 > 0x10000) {
            gob->gob_work0 -= 0x10000;
            frameSequenceIndex = gob->gob_work1 - 1;
            gob->gob_work1 = frameSequenceIndex;
            if (frameSequenceIndex == 0) {
                InitPlayerStand(reinterpret_cast<GXObject *>(gob));
                return;
            }
            if (frameSequenceIndex == 3)
                gob->gob_flags ^= 0x80000000UL;
            if (frameSequenceIndex < 0 || frameSequenceIndex > 6) {
                while (gPlayerTurnTransitionState == 0)
                    assert_fail(gPlayerTurnDebugMessage, gob->gob_work1);
            } else
                gob->gob_currentFrameIndex = kPlayerTurnFrameIndices[frameSequenceIndex];
        }
        player_update_horizontal_motion(reinterpret_cast<GXObject *>(gob));
        player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(gob));
        if (draw_character(gBlockAnims, reinterpret_cast<GXObject *>(gob)) == 0) {
            if (gob->gob_work1 > 3)
                gob->gob_flags ^= 0x80000000UL;
            InitPlayerFall(reinterpret_cast<GXObject *>(gob));
            return;
        }
        if (gob->gob_work1 <= 4 && (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != 0 ||
                                    reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != 0)) {
            if (gob->gob_work1 > 3)
                gob->gob_flags ^= 0x80000000UL;
            InitPlayerStand(reinterpret_cast<GXObject *>(gob));
            return;
        }
    } else {
        if (gob->gob_work1 >= 3)
            gob->gob_flags ^= 0x80000000UL;
        InitPlayerTongueLash(gob);
    }
}
}
#include "gex/types.h"
