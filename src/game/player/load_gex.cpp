#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/script_api.h"
extern "C" {

extern void draw_cache_clear(int);
extern char kStrArchiveStartupAssetsLoadingGxData[];
}

extern "C" void LoadGex(void) {
    if (gScriptCurrentGlob == 0) {
        draw_cache_clear(1);
        TracePrintf_Debug(kStrArchiveStartupAssetsLoadingGxData);
        BLOC_LoadReadOnlyBlocks(gArchiveIdlDirectory, 2, &gArchiveCurrentObjectLoadBuffer, &pGlobOffset);
        GEX_IsResolving = 1;
    }
}
