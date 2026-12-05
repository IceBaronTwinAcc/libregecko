#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/terrain_tiles.h"

#include "gex/engine/globals.h"

extern "C" {

extern char kStrLevelRuntimeM1LoadLevel[];
extern char kStrLevelRuntimeLoadMap[];

extern char lpValueName[];
}

extern "C" void m1_load_level(gex::ArchiveDirectory *levelFileHandle, gex::LevelState *level,
                              unsigned int levelNumber) {
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeM1LoadLevel));

    *level = {};

    level->tiles = gLevelTerrainTiles;
    level->directory = levelFileHandle;

    if (M1_IsLoadingMapLevel == 0) {
        gLevelStreamLoadStage = 0;
    } else {
        BLOC_LoadBlocks(levelFileHandle, levelNumber, &level->sectors, &level->map);
        gLevelStreamLoadStage = 4;
    }

    gLevelM1StreamLevelPointer = lpValueName;
    gLevelStreamingLevelIndex = gCurrentLevelIndex;
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeLoadMap));
}
