#include "gex/engine/archive_file.h"
#include "gex/engine/image_cache.h"

#include <cstdio>

#ifdef GEX_NATIVE_RUNTIME_PROBE
#include <cstdarg>
extern "C" {
ImageCacheEntry *gGobTextureCacheEntries;
int gob_texture_cache_slot_count;
char kStrGraphicsRuntimeGOBExtraResolveP[] = "GOB_ExtraResolve on %p\n";
char kStrGraphicsRuntimeSettingUpOtPrefixP[] = "Setting up ot %d prefix %p, header %p, offset %x\n";
char kStrGraphicsRuntimePosition[] = "At position %d,%d\n";
char kStrGraphicsRuntimeRMExtraResolvePTile[] = "RM_ExtraResolve on %p, (tile %d)\n";
char kStrGraphicsRuntimeTileAlreadyLoadedPositionCache[] = "Tile already loaded at position %d, with cache_slot %d\n";
void TracePrintf_Debug(const char *format, ...) {
    char text[256];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
}
}
#endif

bool test_glob_extras() {
    auto *saved_cache = gGobTextureCacheEntries;
    const int saved_count = gob_texture_cache_slot_count;
    auto *saved_terrain_cache = gGraphicsRmTextureCacheEntries;
    const int saved_terrain_count = rm_texture_cache_slot_count;
    unsigned char storage[0x27]{};
    auto *extra = storage + 1;
    gex::write_archive_half(extra + 0x14, 1);
    gex::write_archive_half(extra + 0x1c, 2);
    ImageCacheEntry cache[3]{};
    gGobTextureCacheEntries = cache;
    const uint32_t expected[4][2] = {
        {0x29140015, 0x80fc0008}, {0x290a0095, 0x807e0088}, {0x29050115, 0x803f0108}, {0x29140195, 0x80fc0188}};
    bool ok = true;
    for (unsigned bank = 0; bank < 4; ++bank) {
        cache[0] = {0, {0x145, 0x129}};
        cache[1] = {0, {0x23f, 0x80}};
        cache[2].id = 0x12345678;
        gob_texture_cache_slot_count = 0;
        extra[0x10] = static_cast<unsigned char>(0x40 | bank);
        gex::write_archive_half(extra + 0x12, 0xffff);
        gob_resolve_extra_texture_materials(extra);
        ok &= gex::archive_half(extra + 0x12) == 0 && gob_texture_cache_slot_count == 2 &&
              static_cast<uint32_t>(cache[0].id) == expected[bank][0] &&
              static_cast<uint32_t>(cache[1].id) == expected[bank][1] && cache[2].id == 0x12345678 &&
              gex::archive_half(extra + 0x14) == 1 && gex::archive_half(extra + 0x1c) == 2;
        gob_resolve_extra_texture_materials(extra);
        ok &= gob_texture_cache_slot_count == 2;
    }
    extra[0x10] = 0;
    gex::write_archive_half(extra + 0x12, 0xffff);
    gob_resolve_extra_texture_materials(extra);
    ok &= gex::archive_half(extra + 0x12) == 0xffff && gob_texture_cache_slot_count == 2;
    extra[0x10] = 0x40;
    gex::write_archive_half(extra + 0x14, 0);
    gob_resolve_extra_texture_materials(extra);
    ok &= gex::archive_half(extra + 0x12) == 2 && gob_texture_cache_slot_count == 2;
    gGraphicsRmTextureCacheEntries = cache;
    for (unsigned bank = 0; bank < 4; ++bank) {
        cache[0] = {0, {0x145, 0x129}};
        rm_texture_cache_slot_count = 0;
        extra[0x10] = static_cast<unsigned char>(bank);
        gex::write_archive_half(extra + 0x12, 0xffff);
        gex::write_archive_half(extra + 0x14, 1);
        rm_resolve_extra_texture_material(extra);
        ok &= gex::archive_half(extra + 0x12) == 0 && rm_texture_cache_slot_count == 1 &&
              static_cast<uint32_t>(cache[0].id) == expected[bank][0];
        rm_resolve_extra_texture_material(extra);
        ok &= rm_texture_cache_slot_count == 1;
    }
    gex::write_archive_half(extra + 0x12, 0xffff);
    gex::write_archive_half(extra + 0x14, 0);
    rm_resolve_extra_texture_material(extra);
    ok &= rm_texture_cache_slot_count == 1 && gex::archive_half(extra + 0x12) == 0xffff;
    gGobTextureCacheEntries = saved_cache;
    gob_texture_cache_slot_count = saved_count;
    gGraphicsRmTextureCacheEntries = saved_terrain_cache;
    rm_texture_cache_slot_count = saved_terrain_count;
    if (!ok)
        std::fputs("packed GLOB extra cache material or lifetime differs\n", stderr);
    return ok;
}
