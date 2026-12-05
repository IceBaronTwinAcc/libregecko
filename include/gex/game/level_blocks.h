#pragma once

#include "gex/engine/block_requests.h"
#include "gex/game/level_state.h"

namespace gex {
inline int32_t map_width(const LevelState &level) {
    return static_cast<int32_t>(archive_word(level.map + 4));
}
inline int32_t map_height(const LevelState &level) {
    return static_cast<int32_t>(archive_word(level.map + 8));
}

inline unsigned char *resolve_level_slot(const LevelState &level, const unsigned char *slot) {
    const auto link = archive_word(slot);
    return link ? LINK_RESOLVE(level.sectors, link) : nullptr;
}

inline const unsigned char *terrain_grid_slot(const LevelState &level, unsigned x, unsigned y) {
    const auto row = static_cast<int32_t>(y & 0xff3fffffu) >> 22;
    const auto column = static_cast<int32_t>(x & 0xff3fffffu) >> 22;
    const auto stride = static_cast<int32_t>(archive_word(level.map + 0xc));
    return level.map + 0x2c + row * stride + column;
}

inline unsigned terrain_cell_offset(unsigned x, unsigned y) {
    return 8 + ((x & 0xe00000u) >> 20) + ((y & 0xe00000u) >> 17);
}

inline unsigned char *block_row(const LevelState &level, unsigned index) {
    return resolve_level_slot(level, level.block_row_links + index * 4);
}

inline unsigned char *block_for_tile(const LevelState &level, unsigned tile) {
    return block_row(level, tile >> 5) + (tile & 31u) * 16;
}
} // namespace gex

extern "C" {
unsigned char *check_wall_collision_inner(const gex::LevelState *, unsigned int, unsigned int);
unsigned char *tiles_get_alternate_tile_slot(const gex::LevelState *, unsigned int, unsigned int);
const unsigned char *GOB_GetBlockAddress(const gex::LevelState *, int, unsigned int);
unsigned int M1_GetBlockAttributeIDAtPos(const gex::LevelState *, int, int);
unsigned char *TILES_GetBlockAddress(const gex::LevelState *, int, int);
void RM_DrawTiles(const gex::LevelState *, int, int);
}

namespace gex {
inline uint16_t object_block_contour(const LevelState *level, int x, unsigned int y) {
    return archive_half(GOB_GetBlockAddress(level, x, y) + 2);
}
} // namespace gex
