#include "gex/engine/debug.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/script_api.h"

extern "C" {

extern GXObject *gPlayerFaceDamageProxyA;
extern GXObject *gPlayerFaceDamageProxyB;
extern GXObject *gPlayerBodyDamageProxyA;
extern GXObject *gPlayerBodyDamageProxyB;
extern char kStrPlayerRuntimeERRORPlayerAlreadyIntroed[];
extern char kStrPlayerRuntimeDuplicateGxAtLdLd[];

void PlayerInit(GXObject *playerObject) {
    current_rider_object = 0;
    gPlayerPlayerMotionLevelUpdatesPointer = 0;
    platform_support_object = 0;
    gPlayerPlayerFaceSupportTransitionsPointerSlot2 = 0;
    gPlayerPlayerFaceSupportTransitionsPointer = 0;
    gPlayerPlayerStateFlag = 0;
    gPlayerPlayerFaceActionsDamageStateFlagSlot3 = 0;
    player_initialization_state = 0;
    gPlayerTailWhipHitOccurred = 0;
    gPlayerButtonUnk10 = 0;
    gLevelPlayerFaceSupportTransitionsStateFlag = 0;
    player_state_transition_value = 0;
    gPlayerPlayerFaceActionsDamageStateFlagSlot4 = 0;
    gPlayerPlatformContactState = 0;
    gPlayerCollisionType = 0;
    gCameraHorizontalScrollOffset = 0;
    gCollisionCollisionTileResolutionLethalContactsCounter = 0;
    gPlayerDamageRecoveryTimer = 0;
    gPlayerBonusLevelDamageOccurred = 0;
    gNumPlayerBubbles = 0;
    gPlayerOb271StateFlagSlot3 = 0;
    gPlayerVoicePlaybackDelay = -1;
    gPlayerMaximumHorizontalSpeed = 0x50000;
    gPlayerMaximumRunSpeed = 0x80000;

    if (gCurrentLevelIsBonus == 0 && gDemoShowing == 0 && gArchiveIdlPointer != 0)
        gPlayerInitializationComplete = 1;

    if (gPlayerObject != 0) {
        assert_fail(kStrPlayerRuntimeERRORPlayerAlreadyIntroed);
        assert_fail(kStrPlayerRuntimeDuplicateGxAtLdLd, playerObject->gob_xpos, playerObject->gob_ypos);
        GOB_RemoveMapObject(playerObject);
        return;
    }

    gPlayerObject = playerObject;
    GOB_SetObjectDisplayPriority(playerObject, 4);
    gPlayerFaceDamageProxyA = GOB_AddObject(0x12e, 0, 0, gScriptCurrentGlob);
    gPlayerFaceDamageProxyB = GOB_AddObject(0x12e, 0, 0, gScriptCurrentGlob);
    gPlayerBodyDamageProxyA = GOB_AddObject(0x12f, 0, 0, gScriptCurrentGlob);
    gPlayerBodyDamageProxyB = GOB_AddObject(0x12f, 0, 0, gScriptCurrentGlob);
    gPlayerFaceDamageProxyA->gob_currentFrameGroup = 0x5c;
    gPlayerFaceDamageProxyB->gob_currentFrameGroup = 0x5c;
    gPlayerBodyDamageProxyA->gob_currentFrameGroup = 0x5d;
    gPlayerBodyDamageProxyB->gob_currentFrameGroup = 0x5d;
}
}
