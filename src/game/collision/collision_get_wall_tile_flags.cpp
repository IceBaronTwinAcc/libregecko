#include "gex/game/level_blocks.h"
#include "gex/engine/unaligned.h"
#include "gex/game/globals.h"

extern "C" {
extern "C" unsigned int collision_get_wall_tile_flags(const gex::LevelState *level, unsigned int x, unsigned int y) {
    unsigned int id = M1_GetBlockAttributeIDAtPos(level, x, y);
    return gex::load_native_u32(reinterpret_cast<const unsigned char *>(gTileAttributeTable) + id * 32) & 0xef008000;
}
}
