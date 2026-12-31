#include "gex/engine/native_draw_cache.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/game/string_resources.h"

extern "C" {

void assert_fail(const char *, ...);
}

extern "C" void image_cache_clear_linked_entry(void *image) {
    auto *slot = gex::cache_tag(static_cast<unsigned char *>(image) + 18);
    const auto index = gex::signed_half_value(gex::archive_half(slot));
    if (index < 0)
        return;
    if (index >= image_cache_slot_count) {
        assert_fail(kStrGraphicsRuntimeInvalidCacheSlotNumber, index);
        gex_debug_break();
        return;
    }
    gGraphicsDrawCacheClearTableSlot4[index].owner = nullptr;
    gex::write_archive_half(slot, 0xffff);
}
