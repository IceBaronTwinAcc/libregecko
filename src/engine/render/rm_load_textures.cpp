#include "gex/engine/debug.h"
#include "gex/engine/packed_texture.h"

#include "gex/engine/archive_api.h"

extern "C" {
extern char kStrGraphicsRuntimeLoadedTileTextureDataTransferring[], kStrGraphicsRuntimeResolvingTl[],
    kStrGraphicsRuntimeP[], kStrGraphicsRuntimeResolvingTileImage[];
extern char kStrGraphicsRuntimeTransferringCellP[], kStrGraphicsRuntimeAllTextureDataTransferredCells[],
    kStrGraphicsRuntimeAfterRMLoadTexturesFreeblocks[];

void rm_load_textures(void *table, unsigned int rootLink) {
    TracePrintf_Debug(kStrGraphicsRuntimeLoadedTileTextureDataTransferring);
    const auto *lists = gex::texture_location(table, rootLink);
    int count = 0;
    auto visit = [&](bool upload) {
        gex::PackedTextureLinks listLinks{lists};
        auto *cache = rm_texture_cache_entries;
        while (const auto link = listLinks.next()) {
            const auto *list = gex::texture_location(table, link);
            if (!upload) {
                TracePrintf_Debug(kStrGraphicsRuntimeResolvingTl, link);
                TracePrintf_Debug(kStrGraphicsRuntimeP, list);
            }
            gex::PackedTextureLinks cellLinks{list};
            while (const auto cellLink = cellLinks.next()) {
                const auto *cell = gex::texture_location(table, cellLink);
                if (!upload) {
                    TracePrintf_Debug(kStrGraphicsRuntimeResolvingTileImage, cellLink);
                    TracePrintf_Debug(kStrGraphicsRuntimeP, cell);
                }
                auto rect = gex::texture_rectangle(cell);
                if (!rect.w)
                    continue;
                if (!upload) {
                    ++count;
                    continue;
                }
                image_cache_allocate_packed_texture_rectangle(&rect);
                TracePrintf_Debug(kStrGraphicsRuntimeTransferringCellP, cell, rect.x, rect.y);
                upload_packed_texture_pixels(rect, cell + gex::retail_block_word_bytes);
                (cache++)->pos = {rect.x, rect.y};
            }
        }
    };
    visit(false);
    gGraphicsRmTextureCacheEntries = rm_texture_cache_entries;
    visit(true);
    TracePrintf_Debug(kStrGraphicsRuntimeAllTextureDataTransferredCells, count);
    BLOC_FreeBlocks(static_cast<unsigned char **>(table));
    TracePrintf_Debug(kStrGraphicsRuntimeAfterRMLoadTexturesFreeblocks, static_cast<long>(nblocksFree));
    rm_texture_cache_slot_count = 0;
}
}
