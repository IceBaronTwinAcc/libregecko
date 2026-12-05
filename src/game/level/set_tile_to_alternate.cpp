#include "gex/game/level_blocks.h"

#include "gex/engine/level_api.h"

extern "C" void SetTileToAlternate(unsigned int tileX, unsigned int tileY) {
    if ((int)tileX < 0)
        return;
    if ((int)tileY < 0)
        return;
    auto *level = gBlockAnims;
    if ((int)tileX >= gex::map_width(*level) || (int)tileY >= gex::map_height(*level))
        return;
    auto *alternateTileSlot = tiles_get_alternate_tile_slot(level, tileX, tileY);
    if (alternateTileSlot == 0)
        return;
    const auto *blockData = check_wall_collision_inner(level, tileX, tileY);
    if (blockData == 0)
        return;
    gex::write_archive_half(alternateTileSlot, gex::archive_half(blockData + 10));
}
