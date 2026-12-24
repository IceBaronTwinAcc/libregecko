#include "gex/game/globals.h"
#include <cstdio>
#include <cstdlib>

struct GXObject;

extern "C" {
unsigned char gLevelStartDoorFlags[144];
unsigned int object256_draw_palette_table[6];
int gPlayerHitPointCount, gPlayerMaxHitPoints = 3, gPlayerExtraLifeCount = 3, gPlayerScaleResetEnabled = 1;
int gPlayerPendingPickupType = 4, gEatenObjectQueue[3] = {6, 3, 5};
int gPlayerPauseEffectScaleXStep = 0xc0000, gPlayerPauseEffectScaleYStep = 0x80000, gPlayerPauseEffectScale = 0x10000,
    gPlayerPauseEffectSpawnCountdown;
int gPlayerPauseEffectPaletteByFrame[9] = {
    0x1f811f81, 0x1b811b81, 0x17811781, 0x13811b81, 0x0f810f81, 0x0b810b81, 0x07810781, 0x03810381, 0x00810081,
};
int gPlayerPauseInputEdgeConsumed = 1, gPlayerPauseInputReleaseSeen;
char kStrPlayerRuntimePUE[] = "P A U S E D";
int gPlayerPendingContactHudIcon = -1;
int gBonusLevelState[7];
int gLevelSelectedDestinationIndex = -1, gLevelStartDoorId, gPlayerLevelEntryMode = -1,
    gPlayerPendingFaceActionState = -1;
int gPlayerPreviousStartDoorId = -1, gPlayerPendingDestinationIndex = -1, gPlayerPendingStartDoorId,
    gPlayerPendingLevelEntryMode = -1;
int gPlayerPendingLevelExitType = -1;
int gPlayerFaceSpinAngle;
int gPlayerDamageRecoveryState, gPlayerDamageAnimationState, gCollisionCollisionTileResolutionLethalContactsStateFlag,
    gPlayerDamageState, gPlayerKnockbackState, gPlayerCollisionGraceFrames;
int player_state_transition_value;
unsigned char gCollisionPlatformTable[1];
int gPlayerButtonUnk10, gRemoteCollectionTimer, gObjectEncounterWaitTimer, gObjectEncounterVoiceLockActive,
    gPlayerGroundContactState;
GXObject *gObject214ActiveInstance;
int gHudCountdownValue, gHudCollectedItemCount, gObject307329PlayerHitFlashState, gObject307329BossDamageState;
int gPlayerHudPickupIconFrames[3], gPlayerHudIconRotation, gPlayerHudIconFrameIndex, gPlayerHudIconAnimationFrame;
int gPlayerPauseEffectFrameIndex, gPlayerPauseEffectFacingFlip, gPlayerPauseEffectXOffsetByFrame[9],
    gPlayerPauseEffectYOffsetByFrame[9], gPlayerPauseEffectScaleByFrame[9];
int gGamePauseEffectX, gGamePauseEffectY, gPlayerPauseEffectAngleByFrame[9], gGamePauseEffectSpawnTimer;
int gPlayerPauseEffectSpawnIndex, gPlayerPauseEffectOffsetX, gPlayerPauseEffectOffsetY, gGamePauseEffectAngle;
int gPlayerCollisionResponseIndex, gPlayerDamageEffectCooldown, gPlayerLastDrawnFrameGroup,
    gPlayerCollisionRecoveryCountdown;
void *gPlayerCollisionObjectCandidates[8];
int gPlayerLethalContactRecoveryFrames, gPlayerKnockbackProgress, gPlayerTailWhipHitOccurred,
    gPlayerDamageGraceCountdown, gPlayerCollisionResponseGroundBySurface[8];
int gPlayerTileContactEffectIndex, gPlayerTileContactAnimationPhase;
struct PlayerTintPaletteStorage {
    int header;
    unsigned short entries[256];
} gPlayerTintPalette;
struct PlayerEffectPalette {
    unsigned int header;
    unsigned short entries[256];
};
PlayerEffectPalette gPlayerDamagePalette, gPlayerPowerupPalette;
int gPlayerDamageEffectBurstsRemaining;
void *gPlayerLevelResourcePointers[4], *gPlayerEffectResourcePointers[3], *gPlayerBubbleGlob, *gSplashGlob;
int gPlayerCollisionResponseCeilingBySurface[8], gPlayerCollisionResponseLeftBySurface[8];
int gPlayerCollisionResponseRightBySurface[8], gPlayerLethalContactResponseByType[8],
    gPlayerTileImpactResponseByType[8], gPlayerCollisionRecoveryByType[8], gPlayerContactEffectByType[8],
    gPlayerLastDrawnFrameIndex;
int gObjectFadeRemovalPending, gObjectTileAnimationFinishGuard;
int gPlayerTileImpactAnimationIndex, gPlayerFaceCrawlTargetAngle, gPlayerSwallowTubeEntryAngle,
    gPlayerHorizontalVelocityBeforeWallStop;
unsigned int gPlayerFaceCrawlSupportLastUpdateFrame;
int gPlayerBoundaryUpdateFrame;
GXObject *gPlayerBoundaryObject, *gPlayerFaceCrawlSupportLastPlayerObject;
int gPlayerMovingPlatformLastUpdateFrame, gPlayerTurnTransitionState, gPlayerFaceCrawlSupportFound,
    gPlayerFaceSupportLastUpdateFrame;
unsigned int gPlayerHudIconRectByFrame[17] = {
    0x1f801c80, 0x9bc09ac1, 0x97c096c1, 0x93c092c1, 0x8fc08ec1, 0x8bc08ac1, 0x87c086c1, 0x83c082c1, 0x1f001c00,
    0x83c082c1, 0x87c086c1, 0x8bc08ac1, 0x8fc08ec1, 0x93c092c1, 0x97c096c1, 0x9bc09ac1, 0,
};
int gSwitchBlockGroupOneState, gSwitchBlockGroupOnePressCount, gSwitchBlockGroupTwoPressCount,
    gSwitchBlockGroupThreeState, gSwitchBlockGroupTwoState, gSwitchBlockGroupThreePressCount;
int gCameraStartXPosition, gCameraStartYPosition;
int gCameraTargetXPosition, gCameraTargetYPosition, gPlayerOb271StateFlagSlot2, gObjectOb271Pointer,
    gCollisionPlatformStateFlag;
unsigned char gPlayerPlayerAirborneFaceCrawlTable[4], gPlayerPlayerAirborneFaceCrawlTableSlot2[4],
    gPlayerPlayerAirborneFaceCrawlTableSlot3[4], gPlayerPlayerAirborneFaceCrawlTableSlot4[4];
int gPlayerPickupSelector, gPlayerSwallowedObjectPending, gPlayerPlayerStopFallTongueStateStateFlag,
    gPlayerPlayerStateFlag, gPlayerOb271StateFlag, gPlayerPlayerFaceActionsDamageStateFlagSlot3;
int gPlayerPlayerSideCrawlAttacksStateFlag, gPlayerPlayerFaceActionsDamageStateFlagSlot4, gPlayerPlatformContactState,
    gPlayerCollisionType, gPlayerPlayerFaceActionsDamageStateFlagSlot2;
int gPlayerCollisionTileResolutionLethalContactsState, gPlayerTileCollisionPending, gPlayerPlatformContactPending,
    gPlayerPlayerStartStandingJumpState, gPlayerCollisionResponsePending;
int gPlayerVoicePlaybackDelay, gPlayerPlayerFaceActionsDamageStateFlag, gPlayerBounceVelocityIndex;
int gPlayerTileContactType, gPlayerLethalContactPending, gPlayerCollisionResetPending, gPlayerPickupContactPending;
int gPlayerSideJumpVelocity, gPlayerInitializationComplete, gPlayerCollisionRecoveryPending,
    gCollisionCollisionTileResolutionLethalContactsCounter;
int gPlayerPlayerFaceActionsDamageStateFlagSlot5, gPlayerBonusLevelDamageOccurred, gPlayerDamageRecoveryTimer;
int gCameraHorizontalScrollOffset, gObject271ContactXPosition;
unsigned int gNumPlayerBubbles;
int gPlayerStateWorkValue, gPlayerPlayerSwallowTubePlatformStatePointer,
    gPlayerPlayerSwallowTubePlatformStateStateValue, gPlayerOb271StateFlagSlot3;
int gPlayerCurrentState, player_initialization_state;
int gPlayerMaximumHorizontalSpeed = 0x50000, gPlayerMaximumRunSpeed = 0x80000;
unsigned int gPlayerBonusRemoteCollectionMask;
int gPlayerHorizontalStopDetected, gPlayerAirVelocity;
int gPlayerDamageBounceParameters[4][3] = {
    {0, 0xb0000, 5},
    {0, 0xc0000, 7},
    {0, 0xd0000, 9},
    {0, 0xf0000, 11},
};
int gPlayerWallKnockbackParameters[4][3] = {
    {0x40000, -0x40000, 2},
    {0x70000, -0x60000, 4},
    {0xa0000, -0x80000, 6},
    {0xd0000, -0xa0000, 8},
};
int player_transition_state, gCollectibleFlyCount;
GXObject *gPlayerObject;
int kPlayerBubbleMotionSteps[4] = {8, 6, 10, 14};

void gex_mark_bonus_level_visited(int level) {
    // The retail level directory only sets the bonus bit for levels 56-60.
    constexpr int first_bonus_level = 56;
    constexpr int bonus_level_count = 5;
    if (level < first_bonus_level || level >= first_bonus_level + bonus_level_count) {
        std::fprintf(stderr, "Invalid level %d marked as a retail bonus level\n", level);
        std::abort();
    }
    gBonusLevelState[level - first_bonus_level] = 1;
}
}
