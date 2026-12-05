#include "gex/engine/parallax.h"
#include "gex/game/object.h"

gex::ParallaxArchive gex::parallax_archives[parallax_capacity];

extern "C" {
int gLevelMapVisibleLevelCount, gTitleScreenCheatProcessed;
unsigned char gCurrentCheatCode = 0xb;
unsigned char gLevelMapDecorationEnabled, gLevelMapPasswordEntryMode, gLevelMapPasswordRestoreMode;
int gLevelMapDecorationScrollPosition, gLevelMapPasswordCursorIndex, gLevelMapPasswordExpiryFrame,
    gLevelMapSelectionInitialized;
int gLevelFinishEffectFrameGroup, gLevelFinishEffectVerticalVelocity, gObjectOb212VoiceAnimationTimer,
    gObjectMenuVoiceSituation, gLevelFinishEffectLifetime;
unsigned char gObjectTitleMusicPreviewPending;
unsigned char gLevelMapPasswordText[10];
int gLevelMapPaletteFadeState;
char gPasswordEnter[9];
char kStrLevelMapManyParallaxsOneLevel[] = "ERROR: To many parallaxs in one level!\n";
int gHasShownMapRemoteTutorial, gShowMapTutorials;
int gLevelTransitionProxyCoordinates[9][2];
int gLevelMapPlayerInitialized, gLevelMapPlayerPathSpeed, gLevelMapPlayerInitializationDone,
    gLevelMapSelectedRemoteIndex, gLevelMapRemoteSelectionBusy;
GXObject gLevelTransitionPlayerProxy;
int gLevelMapPlayerRenderFrame;
unsigned char gLevelMapDrawRemoteSelectionTableSlot2[0x90];
int gDirectionByQuantizedVectorFlags[16] = {
    0xe00000, 0x200000, 0xa00000, 0x600000, 0xe00000, 0x200000, 0xa00000, 0x600000,
    0,        0,        0x800000, 0x800000, 0xc00000, 0xc00000, 0x400000, 0x400000,
};
int gLevelMapLevelIconFrames[] = {157, 158, 159, 163, 162, 162, 161, 162, 151};
int gLevelMapPlayerTransitionStep = -0x8000, gLevelMapPlayerTransitionFrames = 20, gLevelMapPlayerVerticalPosition,
    gLevelMapPlayerTransitionScale = 0x4000;
char kStrLevelMapCouldnTCreateBarObject[] = "ERROR:Couldn't create bar object\n";
char kStrLevelMapPathDestinationTvDoesNot[] = "Path %ld's destination TV %ld does not exist\n";
char kStrLevelMapTvPathDoesNotExist[] = "TV %ld's path %ld does not exist\n";
char kStrLevelMapCouldnTFindTvLevel[] = "ERROR: Couldn't find TV for level #%ld\n";
}
