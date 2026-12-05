#include "gex/engine/packed_texture.h"

#include <cstdio>
#include <cstring>

extern "C" {
ImageCacheEntry rm_texture_cache_entries[terrain_texture_count], gob_texture_cache_cursor[object_texture_count];
ImageCacheEntry *gGraphicsRmTextureCacheEntries;
int rm_texture_cache_slot_count;
char kStrGraphicsRuntimeLoadedTileTextureDataTransferring[] = "Loaded Tile Texture data... Transferring...\n";
char kStrGraphicsRuntimeResolvingTl[] = "Resolving tl %x to";
char kStrGraphicsRuntimeP[] = " %p\n";
char kStrGraphicsRuntimeResolvingTileImage[] = "Resolving tile image %x to";
char kStrGraphicsRuntimeTransferringCellP[] = "Transferring cell %p to %d,%d\n";
char kStrGraphicsRuntimeAllTextureDataTransferredCells[] = "All texture data transferred. %d cells.\n";
char kStrGraphicsRuntimeAfterRMLoadTexturesFreeblocks[] = "After RM_LoadTextures, freeblocks = %ld\n";
char kStrGraphicsRuntimeLoadedObjectTextureDataTransferring[] = "Loaded Object Texture data... Transferring...\n";
char kStrGraphicsRuntimeTransferringObjectCellPTd[] = "Transferring object cell %p (%td) to %d,%d\n";
char kStrGraphicsRuntimeWH[] = "\tw = %d, h = %d\n";
char kStrGraphicsRuntimeAllTextureDataTransferredObject[] = "All texture data transferred. %d object cells.\n";
char kStrGraphicsRuntimeAfterGOBLoadTexturesFreeblocks[] = "After GOB_LoadTextures, freeblocks = %ld\n";
void gob_load_textures(void *, unsigned int);
void rm_load_textures(void *, unsigned int);
void draw_cache_initialize();
extern CachePos gImageCacheCursor;
extern int16_t gImageCacheColumnMaxWidth;
extern unsigned char **gFreeBlockTable;
extern int gNumFreeDRAMBlocks, nblocksFree, gDRAMBlockSize;
}

namespace {
unsigned uploads;
const unsigned char *pixels[2];
Rect16 rectangles[2];
} // namespace

void upload_packed_texture_pixels(const Rect16 &rect, const unsigned char *data) {
    if (uploads < 2) {
        pixels[uploads] = data;
        rectangles[uploads] = rect;
    }
    ++uploads;
}

bool test_native_texture_loaders() {
    alignas(void *) unsigned char storage[gex::retail_block_bytes + 1]{};
    auto *asset = storage + 1;
    auto put = [&](unsigned offset, uint32_t value) { gex::write_archive_word(asset + offset, value); };
    put(0x100, 0x201);
    put(0x108, 0x301);
    put(0x140, 0x201);
    put(0x144, 0x301);
    put(0x200, 0x401);
    put(0x204, 0x501);
    put(0x300, 0x601);
    put(0x400, 0x10002);
    put(0x404, 0x89abcdef);
    put(0x500, 0x10000);
    put(0x600, 0x20004);
    put(0x604, 0x76543210);
    unsigned char before[gex::retail_block_bytes];
    std::memcpy(before, asset, sizeof(before));
    bool ok = true;
    unsigned char *free_blocks[2]{};
    gFreeBlockTable = free_blocks;
    gDRAMBlockSize = gex::retail_block_bytes;
    draw_cache_initialize();
    for (unsigned pass = 0; pass < 2; ++pass) {
        auto **sectors = gex::allocate_sector_table(1);
        if (!sectors) {
            gFreeBlockTable = nullptr;
            std::fputs("could not allocate native texture sector ownership\n", stderr);
            return false;
        }
        sectors[0] = asset;
        gNumFreeDRAMBlocks = nblocksFree = 0;
        uploads = 0;
        gImageCacheCursor = {5, 297};
        gImageCacheColumnMaxWidth = 0;
        auto *cache = pass ? rm_texture_cache_entries : gob_texture_cache_cursor;
        cache[2].pos = {-1, -1};
        if (pass)
            rm_load_textures(sectors, 0x141);
        else
            gob_load_textures(sectors, 0x101);
        ok &= uploads == 2 && nblocksFree == 1 && free_blocks[0] == asset && pixels[0] == asset + 0x404 &&
              pixels[1] == asset + 0x604 && rectangles[0].w == 2 && rectangles[0].h == 1 && rectangles[1].w == 4 &&
              rectangles[1].h == 2 && cache[0].pos.x == 5 && cache[0].pos.y == 297 && cache[1].pos.x == 5 &&
              cache[1].pos.y == 298 && cache[2].pos.x == -1 && !gex::find_sector_table(asset) &&
              std::memcmp(asset, before, sizeof(before)) == 0;
    }
    gFreeBlockTable = nullptr;
    draw_cache_initialize();
    if (!ok)
        std::fputs("native texture traversal, zero-width skip or archive release differs\n", stderr);
    return ok;
}
