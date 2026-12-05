#include "gex/game/tile_attribute.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/level_api.h"
#include "gex/game/globals.h"

extern "C" {

unsigned int collision_tile_attribute_is_solid(int x, int y) {
    return (gex::tile_attribute_table()[gex::archive_half(GOB_GetBlockAddress(gBlockAnims, x, y) + 6)].flags &
            0x80000000) != 0;
}
}
