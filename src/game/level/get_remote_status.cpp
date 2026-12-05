#include "gex/game/globals.h"
#include "gex/game/level_api.h"
// --- get_remote_status ---

extern "C" unsigned int gLevelRuntimeStateValue;

extern "C" int GetRemoteStatus(unsigned int remoteLevelId) {
    int status;
    int i;
    unsigned int kind;
    if (gLevelRemoteDiscoveryFlags[remoteLevelId] || (gLevelRemoteCollectionFlags[remoteLevelId] & 1))
        status = 1;
    else
        status = 0;
    if (status)
        return status;
    for (i = 0; i < 6; i++) {
        kind = object256_draw_palette_table[i] & 0xff;
        if ((kind == 0 || kind == 1 || kind == 2) &&
            ((object256_draw_palette_table[i] & 0xffff00) >> 8) == remoteLevelId)
            return 2;
    }
    return status;
}
