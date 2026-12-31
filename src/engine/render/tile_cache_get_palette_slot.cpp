#include "gex/engine/vram_uploads.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/palette_source.h"
#include "gex/game/string_resources.h"

extern "C" {

void assert_fail(const char *, ...);
}

extern "C" unsigned short select_tile_clean_one(void *palette, VramPixelEncoding encoding) {
    if (encoding != VramPixelEncoding::native && encoding != VramPixelEncoding::little_endian) {
        assert_fail("Invalid palette pixel encoding");
        gex_debug_break();
        return 0;
    }
    auto *header = static_cast<unsigned char *>(palette) - 4;
    auto *owner = gex::cache_tag(header + 2);
    const auto index = gex::signed_half_value(gex::archive_half(owner));
    const bool large = header[0] != 0;
    auto *head = large ? &gGraphicsDrawCacheClearTableSlot5 : &gGraphicsDrawCacheClearTable;
    auto *entries = large ? gGraphicsDrawCacheClearTableSlot2 : gGraphicsDrawCacheClearTableSlot3;
    const auto count = large ? palette_cache_8bpp_slot_count : palette_cache_4bpp_slot_count;
    if (index < -1 || index >= count) {
        assert_fail(large ? kStrGraphicsRuntimeInvalid8BppClutCache : kStrGraphicsRuntimeInvalidClutCacheSlotNumber,
                    index);
        gex_debug_break();
        return 0;
    }

    DrawCacheEntry *entry;
    if (index >= 0) {
        entry = entries + index;
        entry->prev->next = entry->next;
        entry->next->prev = entry->prev;
    } else {
        entry = head->prev;
        head->prev = entry->prev;
        entry->prev->next = head;
        gex::invalidate_cache_owner(*entry);
        entry->owner = owner;
        gex::write_archive_half(owner, static_cast<uint16_t>(entry - entries));
        const short width = large ? 0x100 : 0x10;
        const Rect16 rect{entry->pos.x, entry->pos.y, width, 1};
        if (encoding == VramPixelEncoding::little_endian)
            queue_packed_vram_upload(rect, static_cast<unsigned char *>(palette));
        else
            queue_vram_upload(rect, palette);
    }
    entry->next = head->next;
    entry->prev = head;
    entry->next->prev = entry;
    head->next = entry;
    return entry->clut;
}
