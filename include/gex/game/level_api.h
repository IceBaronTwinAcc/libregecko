#pragma once

#include "gex/game/globals.h"
#include "gex/game/level_directory.h"
#include "gex/game/level_entry.h"
#include "gex/game/level_state.h"
#include "gex/game/map_groups.h"

extern "C" {
int GetRemoteStatus(unsigned int remoteLevelId);
unsigned int GetTileFlagsAtPosition(unsigned int x, unsigned int y);
extern LevelEntry gLevelEntryMetadataTable[];
extern gex::LevelState *gBlockAnims;
extern volatile int gCameraXPosition;
extern volatile int gCameraYPosition;
extern unsigned char gCurrentCheatCode;
extern int gCurrentLevelId;
extern int gCurrentLevelIndex;
extern volatile int gGameMainLoopState;
extern unsigned char gLevelCompletionState;
extern void *gLevelGexTable;
extern unsigned char gLevelMapPasswordRestoreMode;
extern unsigned char gLevelRemoteDiscoveryFlags[0x90];
extern volatile int gLevelTileDrawingEnabled;
extern unsigned int gObject233CameraDepthScaleHistory[16];
extern char gPasswordEnter[9];
extern unsigned int gPlayerMotionCategory;
extern volatile int gLevelFlowControllerState;
void M1_CloseLevelDirs();
void M1_EnsureLevelLoaded(void);
void PAR_ClearParallaxs();
void SetTileToAlternate(unsigned int tileX, unsigned int tileY);
void level_clear_breakable_help_and_bubble_resources();
void level_enter_noop_hook();
}
