#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/object.h"
#include "gex/game/level_entry.h"
#include "gex/game/object_intro.h"
#include "gex/game/level_intros.h"

#include "gex/engine/globals.h"
#include "gex/engine/level_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/debug.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/script_api.h"
#include "gex/game/string_resources.h"

extern "C" {

extern int gLevelIntroDurationFrames;

extern const char kStrLevelRuntimeLevel[];
extern const char kStrLevelRuntimeWarningNoPlayerThisLevel[];
extern const char kStrLevelRuntimeResetPlayerHitpoints[];
extern const char kStrLevelRuntimeCouldnTFindDoorId[];

extern "C" void GOB_FreeRemovedObjects();
extern "C" void CAMERA_UpdateFollow();
extern "C" void MUS_StopMusic();
extern "C" int MUS_QueuePlay(int);
extern "C" void MUS_PlayMusic();
extern "C" void StartInputPlayback(int, void *, void **);
extern "C" void level_prepare_transition_backdrop();
extern "C" void M1_EnterLevel(gex::LevelState *level) {
    int cameraXScroll = 0;
    int cameraYScroll = 0;
    int object_unk;
    int viewportWidthFixed = 0x1400000;
    int halfViewportWidthFixed = 0xa00000;
    gBlockAnims = level;
    const auto *map = level->map;
    gObject206287IntroductionActive = 0;
    gObject214ActiveInstance = nullptr;
    gLevelLevelStateFlag = 0;
    gLevelTileDrawingSuppressed = 0;
    gLevelM1EnterLevelStateFlagSlot3 = 1;
    gLevelObjectDrawingEnabled = 1;
    gLevelDrawListsKeepAlive = 1;
    gLevelOb259StateFlag = 1;
    gGraphicsM1EnterLevelStateFlag = 0;
    gCameraXPosition = 0;
    gCameraYPosition = 0;
    gLevelOb259Counter = 0;
    gLevelM1PlayLevelStateFlagSlot2 = 0;
    gPlayerObject = 0;
    gLevelMainStateFlag = 0;
    gLevelOb229StateFlag = 0;
    gLevelTransitionRequested = 0;
    gGameWorldFreezeCount = 0;
    gLevelPlayerFaceSupportTransitionsStateFlag = 0;
    gCameraScrollDeltaX = 0;
    gLevelCameraStateFlag = 0;
    gObject259CameraScrollOffset = 0;
    gCameraPlayerVerticalOffset = 0;
    gCameraLevelIntroEnabled = 1;
    gLevelM1EnterLevelStateFlag = 0;
    gObject307FadeSuppressed = 0;
    gRemoteCollectionTimer = 0;
    gObjectEncounterWaitTimer = 0;
    gObjectEncounterVoiceLockActive = 0;
    gPlayerGroundContactState = 0;
    gLevelPlaybackFrameTimer = 1;
    gCurrentLevelIsBonus = gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0x80;
    gGameInitializationState = 0;
    gPlayerScaleResetEnabled = 1;
    gPlayerButtonUnk10 = 0;
    gTileAnimationObjects[3] = 0;
    gTileAnimationObjects[2] = 0;
    gTileAnimationObjects[1] = 0;
    gGameFrameCounter = 4;
    gCameraStartXPosition = -1;
    gTileAnimationObjects[0] = 0;
    level_clear_breakable_help_and_bubble_resources();
    if ((gLevelStartDoorId <= 0) && (gLevelStartDoorFlags[gCurrentLevelIndex] != 0))
        gLevelStartDoorId = gLevelStartDoorFlags[gCurrentLevelIndex];
    gObjectIntroTrackerCount = 0;
    const auto *introGroups = gex::intro_group_links(*level);
    for (auto *slot = introGroups; gex::archive_word(slot); slot += 4)
        ++gObjectIntroTrackerCount;
    if (gObjectIntroTrackerCount != 0) {
        auto **trackers =
            static_cast<ObjectIntroTracker **>(MEM_AllocMem(gObjectIntroTrackerCount * sizeof(ObjectIntroTracker *)));
        M1_ObjectIntroTrackerTable = trackers;
        for (int i = 0; i < gObjectIntroTrackerCount; ++i) {
            auto *group = gex::resolve_intro_group(*level, introGroups + i * 4);
            auto *tracker = OBI_NewObjectIntroTracker(group + 4, static_cast<int>(gex::archive_word(group)),
                                                      GOB_AddMapObject, viewportWidthFixed, 0xf00000, 0, 0,
                                                      gLevelObjectIntroRadius, gLevelObjectIntroRemovalRadius);
            trackers[i] = tracker;
        }
    }
    object_unk = 0;
    if (gObjectIntroTrackerCount > 0) {
        int offset = 0;
        do {
            object_unk++;
            OBI_IntroduceAllImmediate(M1_ObjectIntroTrackerTable[offset++]);
        } while (object_unk < gObjectIntroTrackerCount);
    }
    GOB_FreeRemovedObjects();
    TracePrintf_Debug(reinterpret_cast<const char *>(&kStrArchiveStartupAssetsFreeBlocks), nblocksFree);
    TracePrintf_Debug((char *)&kStrLevelRuntimeLevel);
    if (gLevelM1EnterLevelStateFlag == 0) {
        if (gPlayerObject == 0)
            TracePrintf_Debug((char *)&kStrLevelRuntimeWarningNoPlayerThisLevel);
        else {
            static_cast<GXObject *>(gPlayerObject)->set_load_data(gScriptCurrentGlob);
            if (gLevelStartDoorId < 1) {
                gSwitchBlockGroupOneState = 0;
                gSwitchBlockGroupTwoState = 0;
                gSwitchBlockGroupThreeState = 0;
                gSwitchBlockGroupOnePressCount = 0;
                gSwitchBlockGroupTwoPressCount = 0;
                gSwitchBlockGroupThreePressCount = 0;
            } else if (gCameraStartXPosition < 0)
                assert_fail(reinterpret_cast<const char *>(&kStrLevelRuntimeCouldnTFindDoorId), gLevelStartDoorId);
            else {
                static_cast<GXObject *>(gPlayerObject)->gob_xpos = gCameraStartXPosition;
                static_cast<GXObject *>(gPlayerObject)->gob_ypos = gCameraStartYPosition;
                static_cast<GXObject *>(gPlayerObject)->gob_newState = 1;
            }
            if ((((gCurrentLevelIsBonus == 0) && (gCurrentLevelIndex != 0x44)) && (gLevelStartDoorId < 1)) ||
                (gPlayerLevelEntryMode == 1)) {
                TracePrintf_Debug((char *)&kStrLevelRuntimeResetPlayerHitpoints);
                ResetPlayerHP();
                gPlayerInvincibilityCheatEnabled = 0;
            }
            gPlayerPreviousStartDoorId = gLevelStartDoorId;
            gLevelSelectedDestinationIndex = -1;
            gLevelStartDoorId = -1;
            gPlayerPendingFaceActionState = -1;
            gPlayerPendingDestinationIndex = -1;
            gPlayerPendingStartDoorId = -1;
            gPlayerPendingLevelEntryMode = -1;
            gLevelM1EnterLevelPointer = static_cast<GXObject *>(gPlayerObject)->gob_xpos;
            cameraYScroll = static_cast<GXObject *>(gPlayerObject)->gob_ypos - 0xa80000;
            cameraXScroll = gLevelM1EnterLevelPointer - halfViewportWidthFixed;
            gLevelCameraSomeKindOfLogicPointer = static_cast<GXObject *>(gPlayerObject)->gob_ypos;
            if (cameraXScroll < 0)
                cameraXScroll = 0;
            if (cameraYScroll < 0)
                cameraYScroll = 0;
            object_unk = static_cast<int32_t>(gex::archive_word(map + 4));
            if (object_unk - viewportWidthFixed <= cameraXScroll)
                cameraXScroll = object_unk - viewportWidthFixed - 0x10000;
            object_unk = static_cast<int32_t>(gex::archive_word(map + 8));
            if (object_unk + -0xf00000 <= cameraYScroll)
                cameraYScroll = object_unk + -0xf10000;
            gCameraXPosition = cameraXScroll;
            gCameraYPosition = cameraYScroll;
            object_unk = 0x10;
            do {
                CAMERA_UpdateFollow();
                object_unk--;
            } while (object_unk != 0);
        }
    }
    *(volatile short *)&gGraphicsTilesStateFlagSlot3 = 0;
    *(volatile int *)&gLevelM1PlayLevelStateFlag = gCameraXPosition;
    *(volatile short *)&gCameraPreviousFrameXPosition = 0;
    *(volatile int *)&gLevelM1PlayLevelStateFlagSlot3 = gCameraYPosition;
    if (gLevelIntroObjectsSuppressed == 0) {
        gLevelM1EnterLevelStateFlagSlot2 = 1;
        object_unk = 0;
        if (gObjectIntroTrackerCount > 0) {
            int index = 0;
            do {
                OBI_IntroduceObjects(M1_ObjectIntroTrackerTable[object_unk++], cameraXScroll, cameraYScroll, 1);
                ++index;
            } while (index < gObjectIntroTrackerCount);
        }
        gLevelM1EnterLevelStateFlagSlot2 = 0;
    }
    if (M1_MusicTrack != 0) {
        if (M1_NextMusicTrack == 0)
            MUS_StopMusic();
        else {
            MUS_QueuePlay(M1_NextMusicTrack);
            MUS_PlayMusic();
        }
        level_enter_noop_hook();
        int pendingMusicTrack = M1_MusicTrack;
        M1_MusicTrack = 0;
        gLevelMusicLoadState = pendingMusicTrack;
    }
    if (gDemoShowing != 0)
        StartInputPlayback(0, gLevelGexTable, nullptr);
    gLevelPlaybackPreviousFlowState = gGameLevelFlowState;
    gTransitionLevelId = gCurrentLevelIndex;
    level_prepare_transition_backdrop();
}
}