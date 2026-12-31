#include "gex/engine/vram_uploads.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/vram_uploads.h"
#include "gex/game/string_resources.h"

extern "C" {

void assert_fail(const char *, ...);
void IMG_Unpack(void *, const void *, int);
}

extern "C" DrawCacheEntry *image_clean_one(unsigned char *image) {
    auto *data = image + 20;
    if (!gex::archive_half(data))
        assert_fail(kStrGraphicsRuntimeEmptyImageP, static_cast<void *>(image));
    auto *owner = gex::cache_tag(image + 18);
    const auto index = gex::signed_half_value(gex::archive_half(owner));
    if (index < -1 || index >= image_cache_slot_count) {
        assert_fail(kStrGraphicsRuntimeInvalidCacheSlotNumber, index);
        gex_debug_break();
        return nullptr;
    }
    DrawCacheEntry *entry;
    if (index >= 0) {
        entry = gGraphicsDrawCacheClearTableSlot4 + index;
        entry->prev->next = entry->next;
        entry->next->prev = entry->prev;
    } else {
        const auto format = image[16] & 3u;
        const void *pixels = image;
        ptrdiff_t origin = 0;
        if (image[16] & 4u) {
            const auto height = static_cast<uint8_t>((data[2] + 7u) & 0xf8u);
            const unsigned area = data[3] * static_cast<unsigned>(height);
            const unsigned size = format == 1 ? area : format == 2 ? area * 2 : area >> 1;
            auto *unpacked = reserve_draw_bytes(size);
            IMG_Unpack(unpacked, data + 16, static_cast<int>(size));
            pixels = unpacked;
            origin = 36;
        }
        entry = gGraphicsImageCacheRecordChainPointer.prev;
        gex::invalidate_cache_owner(*entry);
        gGraphicsImageCacheRecordChainPointer.prev = entry->prev;
        entry->prev->next = &gGraphicsImageCacheRecordChainPointer;
        entry->owner = owner;
        gex::write_archive_half(owner, static_cast<uint16_t>(entry - gGraphicsDrawCacheClearTableSlot4));
        process_tile_data(entry, data, pixels, origin, format);
    }
    entry->next = gGraphicsImageCacheRecordChainPointer.next;
    entry->prev = &gGraphicsImageCacheRecordChainPointer;
    entry->next->prev = entry;
    gGraphicsImageCacheRecordChainPointer.next = entry;
    return entry;
}
