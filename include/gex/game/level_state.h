#pragma once

#include "gex/engine/archive_file.h"
#include <stddef.h>

namespace gex {
struct TerrainTile;
struct ResolvedMapData;

struct LevelState {
    ArchiveDirectory *directory;
    unsigned char *map;
    unsigned char **sectors;
    const unsigned char *contour_links;
    uint32_t reserved_10;
    const unsigned char *block_row_links;
    uint32_t reserved_18;
    unsigned char *block_animations;
    TerrainTile *tiles;
    ResolvedMapData *resolved_map;
};

} // namespace gex

extern "C" {
extern gex::LevelState *gMainLevelState, *gTransitionLevelState;
void m1_load_level(gex::ArchiveDirectory *, gex::LevelState *, unsigned int);
int M1_StreamLevel(gex::LevelState *);
void M1_ResolveMap(gex::LevelState *);
void M1_UnloadLevel(gex::LevelState *);
void M1_EnterLevel(gex::LevelState *);
int M1_PlayLevel(gex::LevelState *);
void M1_ProcessBlockAnims(gex::LevelState *);
int M1_GetContourDataFromID(const gex::LevelState *, unsigned int, unsigned int);
int collision_get_vertical_contour_distance(const gex::LevelState *, int, int);
}
