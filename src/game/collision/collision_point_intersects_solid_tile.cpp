#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/unaligned.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"

extern "C" {

extern "C" int collision_point_intersects_solid_tile(unsigned int xPos, unsigned int yPos) {
    const auto *block = GOB_GetBlockAddress(gBlockAnims, xPos, yPos);
    int attr = gex::load_native_u32(reinterpret_cast<const unsigned char *>(gTileAttributeTable) +
                                    gex::archive_half(block + 6) * 32);
    if ((attr & 0x80000000) != 0) {
        if (gex::archive_half(block + 2) == 0)
            return 1;
        int contour = M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims),
                                              gex::archive_half(block + 2), xPos);
        if (contour != 0 && ((yPos & 0xffe00000) + contour) - 0x10000 <= yPos)
            return 1;
    }
    return 0;
}
}
