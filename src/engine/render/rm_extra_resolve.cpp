#include "gex/engine/debug.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/archive_file.h"

extern "C" {
extern char kStrGraphicsRuntimeRMExtraResolvePTile[], kStrGraphicsRuntimeTileAlreadyLoadedPositionCache[];
}

extern "C" void rm_resolve_extra_texture_material(unsigned char *tile) {
    auto *tag = gex::cache_tag(tile + 0x12);
    const auto slot = gex::signed_half_value(gex::archive_half(tag));
    if (slot >= 0 || !gex::archive_half(tile + 0x14)) {
        TracePrintf_Debug(kStrGraphicsRuntimeTileAlreadyLoadedPositionCache, rm_texture_cache_slot_count, slot);
        return;
    }

    TracePrintf_Debug(kStrGraphicsRuntimeRMExtraResolvePTile, static_cast<void *>(tile), rm_texture_cache_slot_count);
    auto &cache = gGraphicsRmTextureCacheEntries[rm_texture_cache_slot_count];
    gex::write_archive_half(tag, static_cast<uint16_t>(rm_texture_cache_slot_count++));
    const auto bank = tile[0x10] & 3u;
    gex::set_image_cache_material(cache, bank);
}
