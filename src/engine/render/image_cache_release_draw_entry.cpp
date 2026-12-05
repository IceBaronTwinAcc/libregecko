#include "gex/engine/archive_file.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/game/string_resources.h"

extern "C" {

void assert_fail(const char *, ...);
}

extern "C" void image_cache_release_draw_entry(char *palette) {
    auto *header = reinterpret_cast<unsigned char *>(palette) - 4;
    const auto index = gex::signed_half_value(gex::archive_half(header + 2));
    if (index < 0)
        return;
    const bool large = header[0] != 0;
    const auto count = large ? palette_cache_8bpp_slot_count : palette_cache_4bpp_slot_count;
    if (index >= count) {
        assert_fail(large ? kStrGraphicsRuntimeInvalid8BppClutCache : kStrGraphicsRuntimeInvalidClutCacheSlotNumber,
                    index);
        gex_debug_break();
        return;
    }
    auto *cache = large ? gGraphicsDrawCacheClearTableSlot2 : gGraphicsDrawCacheClearTableSlot3;
    cache[index].owner = nullptr;
    gex::write_archive_half(header + 2, 0xffff);
}
