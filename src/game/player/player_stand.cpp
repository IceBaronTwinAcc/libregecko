#include "gex/engine/level_api.h"
#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/archive_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/player.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"

#include "gex/engine/globals.h"

extern "C" {

extern unsigned char gPlayerStandDebugMessage[];
void InitPlayerDucking(GXObject *);
void InitPlayerOldMan(GXObject *);

void InitPlayerSlide45(GXObject *);
void InitPlayerLookup(GXObject *);

int collision_get_glue_distance_at_position(void *, GXObject *, int, int);

void IDL_SetIdle(int);
int IDL_Resolve(void);
void PlayerStand(GXObject *playerState) {
    int rightGlueDistance;
    int leftGlueDistance;
    [[maybe_unused]] int c;
    if (gCurrentLevelIndex != 0x44 && !gPlayerKnockbackState && !gGameInitializationState) {
        gPlayerKnockbackState = 1;
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03]) {
            InitPlayerDucking(playerState);
            return;
        }
        if (gPlayerInitializationComplete && gArchiveIdlPointer)
            InitPlayerOldMan(playerState);
        if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] &&
            !reinterpret_cast<unsigned char *>(&gInputControllers)[0x01]) {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15]) {
                InitPlayerTailSlash(playerState);
                return;
            }
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
                InitPlayerStandJumpStart(playerState);
                return;
            }
            if (!reinterpret_cast<unsigned char *>(&gInputControllers)[0x13]) {
                if (!draw_character(gBlockAnims, reinterpret_cast<GXObject *>(playerState))) {
                    InitPlayerFall(reinterpret_cast<GXObject *>(playerState));
                    return;
                }
                if ((!playerState->gob_f110 &&
                     (*(int *)(reinterpret_cast<const unsigned char *>(gTileAttributeTable) +
                               M1_GetBlockAttributeIDAtPos(gBlockAnims, playerState->gob_xpos, playerState->gob_ypos) *
                                   32) &
                      0xc000006)) ||
                    (playerState->rider() && (playerState->rider()->gob_work7 & 0x600))) {
                    InitPlayerSlide45(playerState);
                    return;
                }
                if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02]) {
                    InitPlayerLookup(playerState);
                    return;
                }
                player_update_horizontal_motion(reinterpret_cast<GXObject *>(playerState));
                player_check_horizontal_tile_collision(gBlockAnims, reinterpret_cast<GXObject *>(playerState));
                rightGlueDistance = collision_get_glue_distance_at_position(
                    gBlockAnims, playerState, playerState->gob_xpos + 0x60000, playerState->gob_ypos);
                leftGlueDistance = collision_get_glue_distance_at_position(
                    gBlockAnims, playerState, playerState->gob_xpos - 0x60000, playerState->gob_ypos);
                if (!playerState->gob_f110 &&
                    ((((rightGlueDistance > 0x110000 || rightGlueDistance < (int)0xd8f00000) &&
                       (playerState->gob_flags & 0x80000000))) ||
                     ((leftGlueDistance > 0x110000 || leftGlueDistance < (int)0xd8f00000) &&
                      !(playerState->gob_flags & 0x80000000)))) {
                    VFX_Play(0x18);
                    playerState->gob_currentFrameGroup = 0x41;
                    if (playerState->gob_currentFrameIndex > 0x1d)
                        playerState->gob_currentFrameIndex = 0;
                }
            } else {
                InitPlayerTongueLash(playerState);
                return;
            }
        } else {
            InitPlayerWalk(playerState);
            return;
        }
    }
    if (playerState->gob_work0) {
        playerState->gob_work0--;
        return;
    }
    playerState->gob_work0 = playerState->gob_currentFrameGroup == 0x41 ? 1 : 3;
    if (playerState->gob_currentFrameGroup == 0x29 && !playerState->gob_f110 && gCurrentLevelIndex != 0x44) {
        if (++playerState->gob_work4 == 0xa0) {
            IDL_SetIdle(gLevelPlayerStandTable ? gLevelPlayerStandTable
                                               : gPlayerStandDebugMessage[UTL_ReallyRandom(0xf)]);
        } else if (playerState->gob_work4 > 0xa0 && IDL_Resolve() && gCurrentLevelIndex != 0x1b &&
                   !gPlayerCollisionTileResolutionLethalContactsState) {
            InitPlayerOldMan(playerState);
            return;
        }
    }
    playerState->gob_currentFrameIndex++;
}
}
