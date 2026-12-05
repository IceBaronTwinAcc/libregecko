#pragma once

#include "gex/game/level_state.h"

namespace gex {
struct TerrainTile {
    unsigned char *asset;
    unsigned char *data;
    uint32_t flags;
};

inline constexpr unsigned terrain_tile_count = 700;
inline constexpr unsigned terrain_animation_groups = 64;

void resolve_terrain_tiles(LevelState &);
} // namespace gex

extern "C" {
extern gex::TerrainTile gLevelTerrainTiles[gex::terrain_tile_count];
extern unsigned char *gLevelTerrainAnimationDataPointers[gex::terrain_animation_groups];
void M1_ProcessTileAnims(gex::LevelState *);
void rm_resolve_extra_texture_material(unsigned char *);
}
