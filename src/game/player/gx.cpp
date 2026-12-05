#include "gex/game/globals.h"
#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/script_api.h"
#include "gex/game/string_resources.h"

// --- gx_reset_rot_and_scale ---

extern "C" {
void GX_ResetRotAndScale(GXObject *object)

{
    object->gob_angle = 0;
    if (gPlayerScaleResetEnabled != 0) {
        object->gob_xScale = 0x10000;
        object->gob_yScale = 0x10000;
    }
    return;
}
}

// --- gx_resolve ---
extern "C" {

extern const char kStrArchiveStartupAssetsResolvingGxData[];

int GX_Resolve(void) {
    if (gScriptCurrentGlob == 0 && GEX_IsResolving != 0) {
        if (pGlobOffset == 0)
            return 0;
        GEX_IsResolving = 0;
        TracePrintf_Debug(kStrArchiveStartupAssetsResolvingGxData);
        gScriptCurrentGlob = GOB_ResolveLoadObject(gArchiveCurrentObjectLoadBuffer, gex::archive_word(pGlobOffset));
        TracePrintf_Debug(kStrArchiveStartupAssetsFreeBlocks, nblocksFree);
    }
    return 1;
}
}
