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

extern "C" DrawCacheEntry *image_operation(unsigned char *image) {
    auto *first = image + 20;
    if (!gex::archive_half(first)) {
        assert_fail(kStrGraphicsRuntimeEmptyImageP, static_cast<void *>(image));
        gex_debug_break();
        return nullptr;
    }
    auto *owner = gex::cache_tag(image + 18);
    const auto index = gex::signed_half_value(gex::archive_half(owner));
    if (index < -1 || index >= image_cache_slot_count) {
        assert_fail(kStrGraphicsRuntimeInvalidCacheSlotNumber, index);
        gex_debug_break();
        return nullptr;
    }
    const auto format = image[16] & 3u;
    DrawCacheEntry *last;
    DrawCacheEntry *start;
    if (index >= 0) {
        last = gGraphicsDrawCacheClearTableSlot4 + index;
        start = last->next;
        for (auto *tile = first; gex::archive_half(tile); tile += 8)
            start = start->prev;
        start->prev->next = last->next;
        last->next->prev = start->prev;
    } else {
        const void *pixels = image;
        ptrdiff_t origin = 0;
        if (image[16] & 4u) {
            unsigned size = 0;
            int32_t highest = 0;
            auto *tile = first;
            for (; gex::archive_half(tile); tile += 8) {
                const auto id = gex::signed_half_value(gex::archive_half(tile));
                if (id > highest) {
                    const unsigned height = (tile[2] + 7u) & ~7u;
                    const unsigned area = tile[3] * height;
                    size += format == 1 ? area : format == 2 ? area * 2 : area >> 1;
                    highest = id;
                }
            }
            auto *unpacked = reserve_draw_bytes(size);
            tile += 8;
            IMG_Unpack(unpacked, tile, static_cast<int>(size));
            pixels = unpacked;
            origin = tile - image;
        }
        last = gGraphicsImageCacheRecordChainPointer.prev;
        start = &gGraphicsImageCacheRecordChainPointer;
        for (auto *tile = first; gex::archive_half(tile); tile += 8) {
            start = start->prev;
            gex::invalidate_cache_owner(*start);
            process_tile_data(start, tile, pixels, origin, format);
        }
        last->owner = owner;
        gex::write_archive_half(owner, static_cast<uint16_t>(last - gGraphicsDrawCacheClearTableSlot4));
        gGraphicsImageCacheRecordChainPointer.prev = start->prev;
        start->prev->next = &gGraphicsImageCacheRecordChainPointer;
    }
    last->next = gGraphicsImageCacheRecordChainPointer.next;
    gGraphicsImageCacheRecordChainPointer.next->prev = last;
    gGraphicsImageCacheRecordChainPointer.next = start;
    start->prev = &gGraphicsImageCacheRecordChainPointer;
    return last;
}
