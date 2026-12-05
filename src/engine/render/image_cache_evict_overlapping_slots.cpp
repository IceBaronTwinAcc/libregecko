#include "gex/engine/debug.h"
#include "gex/engine/native_draw_cache.h"
using TileSlotStruct = DrawCacheEntry;
#include "gex/engine/vram_uploads.h"
extern "C" {

extern char kStrGraphicsRuntimeReservingSlot[];

void image_cache_evict_overlapping_slots(Rect16 *cache, int initialise) {
    TileSlotStruct *slot;
    TileSlotStruct *next;
    int left = cache->x;
    int top = cache->y;
    slot = gGraphicsImageCacheRecordChainPointer.next;
    int right = cache->x + cache->w;
    int bottom = cache->y + cache->h;
    // Evict stale cache entries before reusing overlapping texture memory.
    while (slot != &gGraphicsImageCacheRecordChainPointer) {
        if (bottom <= slot->pos.y || slot->pos.y + 32 <= top || slot->pos.x >= right || slot->pos.x + 16 <= left) {
            slot = slot->next;
            continue;
        }
        slot->prev->next = slot->next;
        next = slot->prev->next;
        slot->next->prev = slot->prev;
        if (initialise)
            slot->prev = 0;
        if (slot->owner) {
            gex::write_archive_half(slot->owner, 0xffff);
            slot->owner = 0;
        }
        slot->next = 0;
        slot = next;
        TracePrintf_Debug(kStrGraphicsRuntimeReservingSlot, slot->pos.x, slot->pos.y);
    }
}
}