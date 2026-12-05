#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"

#include "gex/engine/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"

extern "C" {

extern char kStrLevelMapPathDestinationTvDoesNot[];
extern char kStrLevelMapTvPathDoesNotExist[];
void input_restore_saved_bindings(void);
GXObject *GOB_FindWithWork0(int, int);

int map_resolve_player_tv_destination(GXObject *, int);
void map_select_only_available_branch(GXObject *, const GXObject *, int);
void map_choose_shortest_turn_direction(void *);
void map_step_player_along_motion_path(GXObject *, int);
}

/* WARNING: Globals starting with '_' overlap smaller symbols at the same address */

extern "C" void MapPlayerDoIt(void *player)

{
    auto *playerObject = static_cast<GXObject *>(player);
    int savedWorkValue;
    unsigned int transitionFlags;
    int destinationIndex;
    GXObject *destinationTv;
    GXObject *nextDestinationTv;
    GXObject *tv;

    if (gLevelTransitionProxyCoordinates[4][0] != 0) {
        return;
    }
    if (gLevelMapPlayerInitializationDone == 0) {
        gLevelMapPlayerInitializationDone = 1;
        transitionFlags = map_resolve_player_tv_destination(playerObject, 0);
        playerObject->gob_work1 = (playerObject->gob_work1 & 0xffff0000) | transitionFlags;
        SND_PlaySoundNoPosition(0x9a, 0xff);
        tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
        gLevelTransitionProxyCoordinates[5][0] = 1;
        playerObject->gob_work3 = 0xfffffffa;
        if ((tv->gob_work3 & 0x10000000) != 0) {
            playerObject->gob_work3 = 0xffffffe7;
            gLevelMapPlayerTransitionStep = 0x8000;
        } else {
            gLevelMapPlayerTransitionStep = 0x20000;
        }
        destinationIndex = playerObject->gob_work3 + -10;
        playerObject->gob_work3 = destinationIndex;
        gLevelTransitionProxyCoordinates[5][1] = 2 - destinationIndex;
        gLevelTransitionProxyCoordinates[7][1] = (int)(0x10000 / gLevelTransitionProxyCoordinates[5][1]);
        playerObject->gob_xScale = 0;
        playerObject->gob_yScale = 0;
        gLevelMapPlayerVerticalPosition =
            playerObject->gob_ypos - gLevelTransitionProxyCoordinates[5][1] * gLevelMapPlayerTransitionStep;
    }
    if ((gLevelTransitionProxyCoordinates[5][0] != 0) && (playerObject->gob_work3 == -2)) {
        gLevelTransitionProxyCoordinates[5][0] = 0;
        playerObject->gob_xScale = 0x10000;
        playerObject->gob_yScale = 0x10000;
        playerObject->gob_work3 = 0;
        return;
    }
    if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x16] != '\0') && (gLevelSelectReturnRequested != 0)) {
        gGameLevelFlowState = 0;
        gLevelTransitionRequested = 1;
        input_restore_saved_bindings();
        return;
    }
    if (playerObject->gob_work3 < -2) {
        return;
    }
    transitionFlags = playerObject->gob_work7;
    if ((transitionFlags & 0xfff0) < 0x1900) {
        transitionFlags = (((transitionFlags + 0x10) ^ transitionFlags) & 0xfff0) ^ transitionFlags;
    } else {
        switch (transitionFlags & 0xf) {
        case 1:
            VSIT_PlayVoiceSituation(8);
            VFX_Play(8);
            break;
        case 2:
            VSIT_PlayVoiceSituation(0x2e);
            VFX_Play(0x2e);
            break;
        case 3:
            VSIT_PlayVoiceSituation(0x1e);
            VFX_Play(0x1e);
            break;
        case 4:
        case 7:
            VSIT_PlayVoiceSituation(0x39);
            VFX_Play(0x39);
            break;
        case 6:
            VSIT_PlayVoiceSituation(0x27);
            VFX_Play(0x27);
            break;
        default:
            break;
        }
        transitionFlags = playerObject->gob_work7 & 0xffff000f;
    }
    playerObject->gob_work7 = transitionFlags;
    if (playerObject->gob_work3 == -2) {
        SND_PlaySoundNoPosition(0x99, 0xff);
        tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
        gLevelSelectedDestinationIndex = tv->gob_work1;
        gLevelStartDoorId = tv->gob_work2;
        gCurrentLevelIndex = tv->gob_work1;
        gGameLevelFlowState = 2;
        gLevelTransitionRequested = 1;
        input_restore_saved_bindings();
        return;
    }
    if (playerObject->gob_work0 == 0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] == '\0') {
            if (gLevelMapRemoteSelectionBusy != 0) {
                return;
            }
            if ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != '\0') ||
                (gInputCharacterCode == '\r')) {
                tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
                if (tv == nullptr) {
                    return;
                }
                destinationIndex = tv->gob_work1;
                if (destinationIndex < 0) {
                    return;
                }
                if (((gLevelEntryMetadataTable[destinationIndex].info & 0x200) != 0) &&
                    ((gLevelRemoteCollectionFlags[destinationIndex] & 2) != 0)) {
                    return;
                }
                if (gCurrentLevelIndex == destinationIndex) {
                    if ((tv->gob_work3 & 0xff) != '\x01') {
                        return;
                    }
                    gLevelTransitionProxyCoordinates[4][1] = tv->gob_work2;
                    gLevelTransitionProxyCoordinates[4][0] = 1;
                    gLevelTransitionProxyCoordinates[6][1] = 0;
                    return;
                }
                if ((gLevelRemoteCollectionFlags[destinationIndex] & 1) == 0) {
                    return;
                }
                playerObject->gob_work3 = 0xfffffffa;
                if ((tv->gob_work3 & 0x10000000) != 0) {
                    playerObject->gob_work3 = 0xffffffe7;
                    gLevelMapPlayerTransitionStep = 0xffff8000;
                } else {
                    gLevelMapPlayerTransitionStep = 0xfffe0000;
                }
                gLevelTransitionProxyCoordinates[5][1] = 2 - playerObject->gob_work3;
                gLevelTransitionProxyCoordinates[7][1] = (int)(0x10000 / gLevelTransitionProxyCoordinates[5][1]);
                playerObject->gob_currentFrameGroup = 0x18;
                playerObject->gob_work2 = 8;
                savedWorkValue = playerObject->gob_work6;
                playerObject->gob_work6 = 0;
                playerObject->gob_work5 = savedWorkValue;
                map_choose_shortest_turn_direction(player);
                return;
            }
        }
        if (gLevelMapRemoteSelectionBusy != 0) {
            return;
        }
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x0f] != '\0') {
            tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
            destinationIndex = tv->gob_work4;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x10] != '\0') {
            tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
            destinationIndex = tv->gob_work5;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x11] != '\0') {
            tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
            destinationIndex = tv->gob_work6;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x12] != '\0') {
            tv = GOB_FindWithWork0(0xdc, playerObject->gob_work1 & 0xffff);
            destinationIndex = tv->gob_work7;
        } else {
            return;
        }
        if (destinationIndex < 1) {
            return;
        }
        destinationTv = GOB_FindWithWork0(0xdd, destinationIndex);
        if (destinationTv == nullptr) {
            TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelMapTvPathDoesNotExist),
                              playerObject->gob_work1 & 0xffff, destinationIndex);
            return;
        }
        tv = GOB_FindWithWork0(0xdc, destinationTv->gob_work1);
        if (tv == nullptr) {
            TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelMapPathDestinationTvDoesNot), destinationIndex,
                              destinationTv->gob_work1);
            return;
        }
        if (((tv->gob_work3 & 0x200) != 0) && ((gLevelRemoteCollectionFlags[tv->gob_work1] & 1) == 0)) {
            return;
        }
        if ((tv->gob_work3 & 0x100) != 0) {
            map_select_only_available_branch(playerObject, tv, playerObject->gob_work1 & 0xffff);
        }
        gex::level_transition_player_proxy() = *destinationTv;
        EnemyInitPath(&gex::level_transition_player_proxy());
        gex::level_transition_player_proxy().gob_yVel = 0;
        gex::level_transition_player_proxy().gob_work0 = 0;
        gex::level_transition_player_proxy().gob_work2 = 0;
        gex::level_transition_player_proxy().gob_work3 = destinationTv->gob_work3;
        gex::level_transition_player_proxy().gob_work5 = 0;
        gex::level_transition_player_proxy().gob_work1 = 0x18000;
        gex::level_transition_player_proxy().gob_work6 = 0;
        gex::level_transition_player_proxy().gob_work7 = destinationTv->gob_work7;
        gLevelTransitionProxyCoordinates[8][0] = destinationTv->gob_xpos;
        gLevelTransitionProxyCoordinates[8][1] = destinationTv->gob_ypos;
        gex::level_transition_player_proxy().gob_xpos = gLevelTransitionProxyCoordinates[8][0];
        gex::level_transition_player_proxy().gob_ypos = gLevelTransitionProxyCoordinates[8][1];
        playerObject->gob_work0 = 1;
        transitionFlags = destinationTv->gob_work1;
        playerObject->gob_currentFrameIndex = 0;
        playerObject->gob_work4 = 0;
        playerObject->gob_work3 = 1;
        playerObject->gob_work1 = (playerObject->gob_work1 & 0xffff0000) | transitionFlags;
        gLevelMapPlayerRenderFrame = 0;
    }
    destinationIndex = gex::level_transition_player_proxy().gob_newState;
    if (-1 < playerObject->gob_work3) {
        gex::level_transition_player_proxy().gob_xold = gex::level_transition_player_proxy().gob_xpos;
        gex::level_transition_player_proxy().gob_yold = gex::level_transition_player_proxy().gob_ypos;
        gex::level_transition_player_proxy().gob_oldFlags = gex::level_transition_player_proxy().gob_flags;
        gex::level_transition_player_proxy().gob_oldGroup = gex::level_transition_player_proxy().gob_currentFrameGroup;
        gex::level_transition_player_proxy().gob_oldIndex = gex::level_transition_player_proxy().gob_currentFrameIndex;
        gex::level_transition_player_proxy().gob_leftEdge = 0;
        gex::level_transition_player_proxy().gob_rightEdge = 0;
        gex::level_transition_player_proxy().gob_topEdge = 0;
        gex::level_transition_player_proxy().gob_bottomEdge = 0;
        volatile uint32_t &gLevelMapStorageReference = gex::level_transition_player_proxy().gob_flags2;
        uint32_t flags = gLevelMapStorageReference;
        uint32_t nextFlags = flags ^ ((gLevelMapStorageReference * 2 ^ flags) & 0x200);
        gLevelMapStorageReference = nextFlags;
        gLevelMapStorageReference = nextFlags & 0xfffffeff;
        map_step_player_along_motion_path(&gex::level_transition_player_proxy(), gLevelMapPlayerPathSpeed);
        if (destinationIndex != gex::level_transition_player_proxy().gob_newState) {
            if ((playerObject->gob_work1 & 0xffff0000) == 0) {
                playerObject->gob_work3 = 0xffffffff;
            } else {
                nextDestinationTv = GOB_FindWithWork0(0xdd, (playerObject->gob_work1 >> 0x10) & 0xffff);
                gex::level_transition_player_proxy() = *nextDestinationTv;
                EnemyInitPath(&gex::level_transition_player_proxy());
                gex::level_transition_player_proxy().gob_yVel = 0;
                gex::level_transition_player_proxy().gob_work0 = 0;
                gex::level_transition_player_proxy().gob_work2 = 0;
                gex::level_transition_player_proxy().gob_work3 = nextDestinationTv->gob_work3;
                gex::level_transition_player_proxy().gob_work5 = 0;
                gex::level_transition_player_proxy().gob_work1 = 0x18000;
                gex::level_transition_player_proxy().gob_work6 = 0;
                gex::level_transition_player_proxy().gob_work7 = nextDestinationTv->gob_work7;
                gLevelTransitionProxyCoordinates[8][0] = nextDestinationTv->gob_xpos;
                gLevelTransitionProxyCoordinates[8][1] = nextDestinationTv->gob_ypos;
                transitionFlags = nextDestinationTv->gob_work1;
                gex::level_transition_player_proxy().gob_xpos = gLevelTransitionProxyCoordinates[8][0];
                gex::level_transition_player_proxy().gob_ypos = gLevelTransitionProxyCoordinates[8][1];
                playerObject->gob_currentFrameIndex = 0;
                playerObject->gob_work4 = 0;
                playerObject->gob_work3 = 1;
                playerObject->gob_work1 = transitionFlags | (playerObject->gob_work1 & 0xffff0000);
                playerObject->gob_work1 = transitionFlags & 0xffff;
            }
        }
        if (gex::level_transition_player_proxy().gob_f114 == -1) {
            gex::level_transition_player_proxy().gob_f110 = 0;
        }
        gex::level_transition_player_proxy().gob_f114 = -1;
    }
    return;
}