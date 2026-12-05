#include "gex/types.h"
#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/level_state.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/string_resources.h"
extern "C" {

extern void GFX_FreeImageCache();
extern void FreeSFX(void);
extern const char kLevelReleaseBeforeCleanupTraceText[];

extern const char kLevelReleaseBeforeUnloadTraceText[];
extern const char kLevelReleaseAfterUnloadTraceText[];
void M1_FreeLevel(void) {
    if (gLevelTileDrawingEnabled != 0 && (s32)gLevelLoadedLevelIndex >= 0) {
        TracePrintf_Debug(reinterpret_cast<const char *>(kLevelReleaseBeforeCleanupTraceText));
        PAR_ClearParallaxs();
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrArchiveStartupAssetsFreeBlocks), nblocksFree);
        OBT_FreeObjectTextureMaps();
        GFX_FreeImageCache();
        FreeSFX();
        TracePrintf_Debug(reinterpret_cast<const char *>(kLevelReleaseBeforeUnloadTraceText));
        M1_UnloadLevel(gMainLevelState);
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrArchiveStartupAssetsFreeBlocks), nblocksFree);
        TracePrintf_Debug(reinterpret_cast<const char *>(kLevelReleaseAfterUnloadTraceText));
        gLevelLoadedLevelIndex = -1;
        M1_CloseLevelDirs();
    }
}
}