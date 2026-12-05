#include "gex/engine/debug.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/engine/render_api.h"
#include "gex/platform/renderer.h"
using CacheEntry = DrawCacheEntry;

extern "C" {
int GEX_WidescreenCacheX(void);
extern char kStrGraphicsRuntimeDRAWCacheClear[];
}

extern "C" void draw_cache_clear(int clearMode) {
    TracePrintf_Debug(kStrGraphicsRuntimeDRAWCacheClear);

    CacheEntry *tail = &gGraphicsImageCacheRecordChainPointer;
    CacheEntry *p = gGraphicsDrawCacheClearTableSlot4;
    do {
        if (p->prev && (clearMode || p->next)) {
            tail->next = p;
            p->prev = tail;
            if (p->owner) {
                gex::write_archive_half(p->owner, 0xffff);
                p->owner = 0;
            }
            tail = p;
        }
        ++p;
    } while (p < gGraphicsDrawCacheClearTableSlot4 + image_cache_slot_count);
    tail->next = &gGraphicsImageCacheRecordChainPointer;
    gGraphicsImageCacheRecordChainPointer.prev = tail;

    CacheEntry *q = gGraphicsDrawCacheClearTableSlot3;
    do {
        q->next = q + 1;
        q->prev = q == gGraphicsDrawCacheClearTableSlot3 ? &gGraphicsDrawCacheClearTable : q - 1;
        if (q->owner) {
            gex::write_archive_half(q->owner, 0xffff);
            q->owner = 0;
        }
        ++q;
    } while (q < gGraphicsDrawCacheClearTableSlot3 + palette_cache_4bpp_slot_count);
    --q;
    q->next = &gGraphicsDrawCacheClearTable;
    p = gGraphicsDrawCacheClearTableSlot2;
    gGraphicsDrawCacheClearTable.prev = q;
    gGraphicsDrawCacheClearTableSlot3[0].prev = &gGraphicsDrawCacheClearTable;
    gGraphicsDrawCacheClearTable.next = gGraphicsDrawCacheClearTableSlot3;

    do {
        p->next = p + 1;
        p->prev = p == gGraphicsDrawCacheClearTableSlot2 ? &gGraphicsDrawCacheClearTableSlot5 : p - 1;
        if (p->owner) {
            gex::write_archive_half(p->owner, 0xffff);
            p->owner = 0;
        }
        ++p;
    } while (p < gGraphicsDrawCacheClearTableSlot2 + palette_cache_8bpp_slot_count);
    --p;
    p->next = &gGraphicsDrawCacheClearTableSlot5;
    gGraphicsDrawCacheClearTableSlot5.prev = p;
    gGraphicsDrawCacheClearTableSlot2[0].prev = &gGraphicsDrawCacheClearTableSlot5;
    gGraphicsDrawCacheClearTableSlot5.next = gGraphicsDrawCacheClearTableSlot2;

    gImageCacheCursor.x = 0x140;
    gImageCacheCursor.y = 0;
    gCelDrawBufferIndex = 0;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = gCelDrawBuffers + gCelDrawBufferIndex;
    *gGraphicsGraphicsQueueSpriteDrawPacketsTable &= 0x00ffffffUL;
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0;

    if (clearMode != 0)
        gex_renderer_reset_vram();
}