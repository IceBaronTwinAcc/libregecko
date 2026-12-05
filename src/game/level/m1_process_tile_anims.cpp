#include "gex/engine/debug.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/terrain_tiles.h"

extern "C" {

[[noreturn]] void gex_exit(int);
extern const char kStrLevelRuntimeTileOutRangeUMax[], kStrLevelRuntimeGTilesUAlreadyFilled[];
}

namespace {
gex::TerrainTile decode_tile(const gex::LevelState &level, const unsigned char *record) {
    return {LINK_RESOLVE(level.sectors, gex::archive_word(record)),
            LINK_RESOLVE(level.sectors, gex::archive_word(record + 4)) + 4, gex::archive_word(record + 8)};
}
} // namespace

void gex::resolve_terrain_tiles(LevelState &level) {
    for (unsigned i = 0; i < terrain_tile_count; ++i)
        level.tiles[i] = {};
    for (auto &tracks : gLevelTerrainAnimationDataPointers)
        tracks = nullptr;

    const auto *group = LINK_RESOLVE(level.sectors, archive_word(level.map + 0x28));
    for (unsigned i = 0; archive_word(group); ++i, group += 4) {
        if (i == terrain_animation_groups) {
            TracePrintf_Debug("Too many terrain animation groups (max %u)\n", terrain_animation_groups);
            gex_exit(10);
        }
        const auto *table = resolve_level_slot(level, group);
        gLevelTerrainAnimationDataPointers[i] = LINK_RESOLVE(level.sectors, archive_word(table));
        for (auto *tile = table + 4; static_cast<int32_t>(archive_word(tile)) > 0; tile += 16) {
            const auto id = archive_word(tile);
            if (id >= terrain_tile_count) {
                TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeTileOutRangeUMax), id,
                                  terrain_tile_count);
                gex_exit(10);
            }
            if (level.tiles[id].asset)
                TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeGTilesUAlreadyFilled), id);
            auto &target = level.tiles[id];
            target = decode_tile(level, tile + 4);
            rm_resolve_extra_texture_material(target.asset);
        }
    }
}

extern "C" void M1_ProcessTileAnims(gex::LevelState *level) {
    for (auto *tracks : gLevelTerrainAnimationDataPointers) {
        for (auto *track = tracks; track && gex::archive_word(track); track += 20) {
            const auto elapsed = gex::archive_word(track + 12) + gex::archive_word(track + 16);
            if (static_cast<int32_t>(elapsed) <= 0x10000) {
                gex::write_archive_word(track + 12, elapsed);
                continue;
            }
            const auto *frames = gex::resolve_level_slot(*level, track);
            auto index = gex::archive_word(track + 8) + 1;
            const auto *frame = frames + index * 12;
            if (!gex::archive_word(frame)) {
                index = 0;
                frame = frames;
            }
            gex::write_archive_word(track + 12, elapsed - 0x10000);
            gex::write_archive_word(track + 8, index);
            level->tiles[gex::archive_word(track + 4)] = decode_tile(*level, frame);
        }
    }
}
