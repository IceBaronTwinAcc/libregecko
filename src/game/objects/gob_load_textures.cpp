#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/packed_texture.h"

extern "C" {
extern char kStrGraphicsRuntimeLoadedObjectTextureDataTransferring[], kStrGraphicsRuntimeTransferringObjectCellPTd[],
    kStrGraphicsRuntimeWH[], kStrGraphicsRuntimeAllTextureDataTransferredObject[],
    kStrGraphicsRuntimeAfterGOBLoadTexturesFreeblocks[];

void gob_load_textures(void *table, unsigned int rootLink) {
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrGraphicsRuntimeLoadedObjectTextureDataTransferring));
    const auto *lists = gex::texture_location(table, rootLink);
    int count = 0;
    auto visit = [&](bool upload) {
        gex::PackedTextureLinks listLinks{lists};
        auto *cache = gob_texture_cache_cursor;
        int emptyLists = 0;
        while (emptyLists < 2) {
            const auto link = listLinks.next();
            if (!link) {
                ++emptyLists;
                continue;
            }
            gex::PackedTextureLinks cellLinks{gex::texture_location(table, link)};
            while (const auto cellLink = cellLinks.next()) {
                const auto *cell = gex::texture_location(table, cellLink);
                auto rect = gex::texture_rectangle(cell);
                if (!rect.w)
                    continue;
                if (!upload) {
                    ++count;
                    continue;
                }
                image_cache_allocate_packed_texture_rectangle(&rect);
                TracePrintf_Debug(kStrGraphicsRuntimeTransferringObjectCellPTd, cell, cache - gGobTextureCacheEntries,
                                  rect.x, rect.y);
                TracePrintf_Debug(kStrGraphicsRuntimeWH, static_cast<uint16_t>(rect.w), static_cast<uint16_t>(rect.h));
                upload_packed_texture_pixels(rect, cell + gex::retail_block_word_bytes);
                (cache++)->pos = {rect.x, rect.y};
            }
        }
    };
    visit(false);
    gGobTextureCacheEntries = gob_texture_cache_cursor;
    visit(true);
    TracePrintf_Debug(reinterpret_cast<const char *>(kStrGraphicsRuntimeAllTextureDataTransferredObject), count);
    BLOC_FreeBlocks(static_cast<unsigned char **>(table));
    TracePrintf_Debug(kStrGraphicsRuntimeAfterGOBLoadTexturesFreeblocks, static_cast<long>(nblocksFree));
    gob_texture_cache_slot_count = 0;
}
}
