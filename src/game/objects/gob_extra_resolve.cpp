#include "gex/engine/debug.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/image_cache.h"

extern "C" {
extern char kStrGraphicsRuntimeGOBExtraResolveP[], kStrGraphicsRuntimeSettingUpOtPrefixP[],
    kStrGraphicsRuntimePosition[];
}

extern "C" void gob_resolve_extra_texture_materials(unsigned char *extra) {
    auto *tag = gex::cache_tag(extra + 0x12);
    if (gex::signed_half_value(gex::archive_half(tag)) >= 0 || !(extra[0x10] & 0x40))
        return;

    TracePrintf_Debug(kStrGraphicsRuntimeGOBExtraResolveP, static_cast<void *>(extra));
    gex::write_archive_half(tag, static_cast<uint16_t>(gob_texture_cache_slot_count));
    const unsigned bank = extra[0x10] & 3u;
    for (auto *header = extra + 0x14; gex::archive_half(header); header += 8) {
        TracePrintf_Debug(kStrGraphicsRuntimeSettingUpOtPrefixP, gob_texture_cache_slot_count,
                          static_cast<void *>(extra), static_cast<void *>(header),
                          static_cast<unsigned>(gex::archive_half(header)));
        auto &cache = gGobTextureCacheEntries[gob_texture_cache_slot_count];
        TracePrintf_Debug(kStrGraphicsRuntimePosition, static_cast<int>(static_cast<uint16_t>(cache.pos.x)),
                          static_cast<int>(cache.pos.y));
        gex::set_image_cache_material(cache, bank);
        ++gob_texture_cache_slot_count;
    }
}
