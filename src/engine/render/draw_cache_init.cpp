#include "gex/engine/debug.h"
#include "gex/engine/native_draw_cache.h"

extern "C" {
unsigned short graphics_pack_clut_id(unsigned int, unsigned int);

void draw_cache_clear(int);
extern char kStrGraphicsRuntimeDRAWCacheInit[];
}
extern "C" void draw_cache_initialize(void) {
    unsigned int x2;
    int y;
    DrawCacheEntry *p;
    TracePrintf_Debug(kStrGraphicsRuntimeDRAWCacheInit);
    p = gGraphicsDrawCacheClearTableSlot4;
    int x = 0x140;
    do {
        int y = 0;
        do {
            p->pos.x = (short)x;
            p->pos.y = (short)y;
            p->owner = 0;
            p->field13 = static_cast<uint8_t>(y);
            y += 0x20;
            p->prev = p;
            ++p;
        } while (y < 0x1e0);
        x += 0x10;
    } while (x < 0x400);
    p = gGraphicsDrawCacheClearTableSlot3;
    x2 = 0x140;
    do {
        y = 0x1e0;
        do {
            p->pos.x = (short)x2;
            p->pos.y = (short)y;
            p->owner = 0;
            p->clut = graphics_pack_clut_id(x2, (unsigned int)y);
            ++y;
            ++p;
        } while (y < 0x200);
        x2 += 0x10;
    } while ((int)x2 < 0x200);
    p = gGraphicsDrawCacheClearTableSlot2;
    unsigned int x3 = 0x200;
    do {
        y = 0x1e0;
        do {
            p->pos.x = (short)x3;
            p->pos.y = (short)y;
            p->owner = 0;
            p->clut = graphics_pack_clut_id(x3, (unsigned int)y);
            ++y;
            ++p;
        } while (y < 0x200);
        x3 += 0x100;
    } while ((int)x3 < 0x400);
    draw_cache_clear(1);
}