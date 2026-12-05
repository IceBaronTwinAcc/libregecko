#include "gex/game/tile_attribute.h"
#include "gex/engine/level_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
// --- get_tile_flags_at_position ---

extern "C" {
unsigned int GetTileFlagsAtPosition(unsigned int x, unsigned int y) {
    unsigned int id = M1_GetBlockAttributeIDAtPos(gBlockAnims, x, y);
    return gex::tile_attribute_table()[id].flags;
}
}
