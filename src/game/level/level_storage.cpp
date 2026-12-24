#include "gex/game/globals.h"
#include "gex/game/level_state.h"
#include "gex/game/map_groups.h"
#include "gex/engine/terrain_tiles.h"

struct GXObject;

namespace {
gex::LevelState main_level;
gex::LevelState transition_level;
gex::ArchiveReadRequest demo_read_request;
} // namespace

extern "C" {
gex::LevelState *gMainLevelState = &main_level;
gex::LevelState *gTransitionLevelState = &transition_level;
int gCurrentLevelIndex;
int gLevelHelpBoxDisplayMode, gGameLevelFlowState, gLevelSelectScreenIndex, gGameGameStateFlagSlot3;
int gLevelDrawListsKeepAlive = 1;
int gObject206287IntroductionActive, gObject259CameraScrollOffset, gCameraPlayerVerticalOffset,
    gObject307FadeSuppressed;
int gLevelExitTelevisionWidth = 0x10000, gLevelExitTelevisionHeight = 0x10000, gPlayerLevelTransitionProgress;
int gLevelCameraTransitionDeltaX = 0xa00000, gLevelCameraTransitionDeltaY = 0x780000, gPlayerLevelTransitionOffsetX,
    gPlayerLevelTransitionOffsetY;
int gLevelStreamingActive = 1;
volatile unsigned char gTransitionBackdropRequested;
volatile int gLevelTileDrawingEnabled;
int gLevelSelectReturnRequested, gPlayerDeathTransitionPending, gPlayerInvincibilityCheatEnabled,
    gLevelIntroDurationFrames = 160, gLevelLoadedLevelIndex = -1;
int gLevelExitTransitionFrame, gLevelExitTransitionMode;
int gGameWorldFreezeCount;
int gDebugVar;
int gGameInitializationState;
int gLevelCameraSomeKindOfLogicPointer, gLevelM1EnterLevelPointer, gLevelM1ExitLevelStateValue, gLevelLevelStateFlag,
    gLevelMainStateFlag;
int gCameraLevelIntroEnabled, gLevelM1ExitLevelStateValueSlot2, gLevelM1EnterLevelStateFlagSlot2,
    gLevelM1ExitLevelStateValueSlot3;
int gCurrentLevelIsBonus, gLevelM1EnterLevelStateFlagSlot3, gGraphicsM1EnterLevelStateFlag;
int gCameraScreenOffsetY, gCameraBarrierPreviousDeltaY, gCameraScreenOffsetX, gCameraBarrierPreviousDeltaX,
    gCameraBarrierHorizontalCrossing, gCameraBarrierVerticalCrossing;
int gLevelCameraHorizontalFollowSpeed = 0x100000, gLevelCameraVerticalFollowSpeed = 0x100000;
int gCameraLeftwardTrackingLeftBoundary = 0xb80000, gCameraLeftwardTrackingRightBoundary = 0xe80000;
int gCameraRightwardTrackingLeftBoundary = 0x580000, gCameraRightwardTrackingRightBoundary = 0x880000;
int gCameraPlayerDeadZoneInitialTop = 0x640000, gCameraPlayerDeadZoneInitialBottom = 0xb40000;
int gCameraPlayerDeadZoneLeft = 0x880000, gCameraPlayerDeadZoneRight = 0xb80000;
int gCameraPlayerDeadZoneTop = 0x640000, gCameraPlayerDeadZoneBottom = 0xb40000;
int gCameraPreviousLeftwardDeadZoneLeft = 0xb80000, gCameraPreviousLeftwardDeadZoneRight = 0xe80000;
int gCameraPreviousRightwardDeadZoneLeft = 0x580000, gCameraPreviousRightwardDeadZoneRight = 0x880000;
int gLevelCameraPreviousUpperDeadZone = 0x640000, gLevelCameraPreviousLowerDeadZone = 0xb40000;
int gLevelCameraAlternateUpperDeadZone = 0x640000, gLevelCameraAlternateLowerDeadZone = 0xb40000;
int gCameraVerticalFollowTransitionState, gLevelCameraHorizontalSpeedHistoryIndex,
    gLevelCameraVerticalDeltaHistoryIndex, gLevelCameraHorizontalDeltaHistoryIndex;
int gLevelPlayerCollisionFlags[16] = {0x1001, 0x1001, 1, 0x101, 0x110, 0x110, 0,    0x1010,
                                      0x1010, 0x1010, 0, 0x101, 0x101, 0x110, 0x10, 0x1010};
int gLevelStreamTransitionActive = 1;
unsigned char gLevelBoundaryLeftBlock[16] = {0, 0, 0, 0, 0, 0, 1};
unsigned char gLevelBoundaryRightBlock[16] = {0, 0, 0, 0, 0, 0, 1};
unsigned char gLevelBoundaryTopBlock[16]{};
unsigned char gLevelBoundaryBottomBlock[16] = {0, 0, 0, 0, 0, 0, 4};
unsigned int gPlayerMotionCategory;
int gPlayerCurrentTransitionState, gLevelCameraHorizontalSpeedAccumulator, gLevelCameraVerticalDeltaAccumulator,
    gLevelCameraVerticalSpeedAccumulator, gLevelCameraHorizontalFollowTarget, gLevelCameraHorizontalDeltaAccumulator,
    gLevelCameraVerticalFollowTarget;
int gLevelCameraVerticalSpeedHistoryIndex, gPlayerCameraLimitTransitionTimer, gPlayerPreviousCollisionResponse,
    gPlayerPlayerTransitionsLifecycleStateFlag;
volatile int gPlayerCameraLimitCachedOrientation;
int gLevelCameraHorizontalSpeedHistory[32], gLevelCameraHorizontalDeltaHistory[8], gLevelCameraVerticalDeltaHistory[2],
    gLevelCameraVerticalSpeedHistory[32];
volatile unsigned int gObject233CameraDepthScale, gCameraDepthScaleOriginX = 0x3300000,
                                                  gCameraDepthScaleOriginY = 0x2200000;
volatile int gCameraWorldOffsetX, gCameraWorldOffsetY;
int gCameraZoomTransitionMode, gCameraMinimumDepthScale = 0x10000;
int gCameraMaximumDepthScale = 0x20000;
int gObjectEncounterRemoteWaitActive, gObjectEncounterScriptWaitActive, gObjectEncounterInputLocked,
    gObject234HitFlashPending;
char gObjectEventTriggeredState, gObjectEventSecondaryState;
unsigned int gObject233CameraDepthScaleHistory[16];
int gObject231VisibleBottomBound, gObject231VisibleLeftBound, gObject231VisibleTopBound, gObject231VisibleRightBound,
    gCollisionSolidTileFound;
volatile int gGameMainLoopState;
volatile int gLevelFlowControllerState;
unsigned char gLevelCompletionState;
int gLevelPlaybackPreviousFrameTime, gLevelPlaybackPreviousFlowState, gLevelPlaybackFrameTimer;
volatile int gObjectIntroTrackerCount;
int gLevelPlayerFaceSupportTransitionsStateFlag, gLevelOb229StateFlag, gLevelM1ExitLevelStateFlag,
    gLevelM1EnterLevelStateFlag;
int gLevelRemoteCollectionDisplayState = -1;
int gLevelOb259Counter, gLevelM1PlayLevelStateFlag, gLevelM1PlayLevelStateFlagSlot2, gLevelM1PlayLevelStateFlagSlot3;
int gLevelTileDrawingSuppressed, gLevelObjectDrawingEnabled, gLevelExitRequested, gLevelTransitionRequested,
    gLevelOb259StateFlag, gLevelIntroObjectsSuppressed;
unsigned char gRemotesGained[0x90], gLevelMapDrawRemoteSelectionTable[0x90];
unsigned char gLevelRemoteCollectionFlags[0x90], gLevelRemoteDiscoveryFlags[0x90];
void GOB_DoIt(GXObject *);
void GOB_DrawList(GXObject *);
void (*gLevelObjectUpdateCallback)(GXObject *) = GOB_DoIt;
void (*gLevelObjectDrawCallback)(GXObject *) = GOB_DrawList;
char kStrLevelRuntimeDrawObjectsHi[] = "Draw Objects Hi\n";
char kStrLevelRuntimeDrawObjectsMid[] = "Draw Objects Mid\n";
char kStrLevelRuntimeDrawTiles[] = "Draw Tiles\n";
char kStrLevelRuntimeSetScrollPosition[] = "Set Scroll Position\n";
char kStrLevelRuntimeProcessCollisions[] = "Process Collisions\n";
char kStrLevelRuntimeProcessObjects[] = "Process Objects\n";
char kStrLevelRuntimeProcessTileAnims[] = "ProcessTileAnims\n";
char kStrLevelRuntimeProcessBlockAnims[] = "ProcessBlockAnims\n";
char kStrLevelRuntimeIntroObjects[] = "Intro Objects\n";
char kStrLevelRuntimeLoadingLevel[] = "Loading Level #%ld\n";
extern const char kStrLevelRuntimeResetPlayerHitpoints[] = "reset player hitpoints\n";
extern const char kStrLevelRuntimeCouldnTFindDoorId[] = "Error: Couldn't find door id #%ld\n";
extern const char kStrLevelRuntimeWarningNoPlayerThisLevel[] = "Warning: No Player in this level\n";
extern const char kStrLevelRuntimeLevel[] = ">>>>>>>>>>>>>>>>>>>>>>>in level<<<<<<<<<<<<<<<<<<<<<<\n";
char kStrLevelRuntimeMaxCels[] = "Max Cels = %ld (%ld)\n";
char kStrLevelRuntimeExitLevel[] = "Exit Level\n";
char kStrLevelRuntimeAviGex002Avi[] = "AVI\\GEX002.AVI";
char kStrLevelRuntimeAviGex001Avi[] = "AVI\\GEX001.AVI";
char kStrLevelRuntimeAviGex000Avi[] = "AVI\\GEX000.AVI";
int gCurrentLevelId;
int M1_IsLoadingMapLevel;
int gLevelStreamingResourceIndex, gLevelStreamLoadStage, gLevelStreamingLevelIndex;
unsigned char **gLevelStreamingResourcePointerTable;
unsigned char *gLevelStreamingResourceCursor;
gex::ArchiveReadRequest *gLevelDemoSequenceReadRequest = &demo_read_request;
void *gLevelGexTable;
int gDemoQueued, gDemoShowing;
int gLevelStreamingRetryCount = 3;
int gLevelMenuAnimationFrames[3] = {0, 9, 36};
extern const int kLevelStreamingRetryResourceIndexes[3] = {4, 5, 6};
int gLevelStandardMusicTracks[10] = {0, 126, 127, 128, 129, 131, 130};
int gLevelBonusMusicTracks[10] = {0, 117, 118, 119, 120, 122, 121};
int gLevelBonusVoiceTracks[4] = {116, 117, 118};
int gLevelLevelVoiceTracks[10] = {0, 111, 115, 114, 112, 112, 113};
int gLevelResultsMusicTracks[4] = {22, 23, 24};
int gLevelTitleMusicTracks[9] = {0, 20, 34, 33, 35, 35, 21};
int gLevLoadingUnk, gSpeechRelated, gLevelPlayerStandTable;
int M1_MusicTrack, M1_NextMusicTrack, gLevelMusicLoadState;
extern const char kStrLevelRuntimeAttemptLoadBytesAreaBytes[] =
    "ERROR: Attempt to load '%ld' bytes into area '%ld' bytes\n";
unsigned char *gLevelTerrainAnimationDataPointers[gex::terrain_animation_groups];
gex::MapGroupEntry *gLevelMapGroups;
Glob *gScriptWorkLoadData;
gex::TerrainTile gLevelTerrainTiles[gex::terrain_tile_count];
gex::LevelState *gBlockAnims;
volatile int gCameraXPosition;
volatile int gCameraYPosition;
int gCameraPreviousXPosition, gLevelCameraStateValue, gCameraScrollDeltaX, gLevelCameraStateFlag, gTransitionLevelId;
short gGraphicsTilesStateFlagSlot3, gCameraPreviousFrameXPosition;
char *gLevelM1StreamLevelPointer;
char lpValueName[4];
char kStrLevelRuntimeM1LoadLevel[] = "M1_LoadLevel\n";
char kStrLevelRuntimeLoadMap[] = "Load Map\n";
extern const char kStrLevelRuntimeNoFileThisLevel[] = "No file %d for this level!\n";
char kStrLevelRuntimeFinishedLoading[] = "finished loading!";
char kStrLevelRuntimeWaitingGxIdleLoad[] = "waiting for GX idle to load";
char kStrLevelRuntimeWaitingGxLoad[] = "waiting for gx to load";
char kStrLevelRuntimeWaitingSpeechLoad[] = "waiting for speech to load";
char kStrLevelRuntimeWaitingMusicLoad[] = "waiting for music to load";
char kStrLevelRuntimeWaitingLevelLoad[] = "waiting for level to load";
char kStrLevelRuntimeWaitingPreloadedLoad[] = "waiting for preloaded to load";
char kStrLevelRuntimeWaitingTilesLoad[] = "waiting for tiles to load";
char kStrLevelRuntime[] = "%s\n";
char kStrLevelRuntimeWaitingSoundLoad[] = "waiting for sound to load";
char kStrLevelRuntimeLoadingSfxSamples[] = "Loading SFX Samples\n";
extern const char kStrLevelRuntimeTileOutRangeUMax[] = "Tile out of range!! (%u), max tiles = %u\n";
extern const char kStrLevelRuntimeGTilesUAlreadyFilled[] = "-----gTiles[%u] already filled!\n";
int gLevelObjectIntroRadius = 0xa00000;
int gLevelObjectIntroRemovalRadius = 0xc00000;
}
