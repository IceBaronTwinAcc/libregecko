#pragma once

#include "gex/engine/image_cache.h"
#include "gex/engine/archive_file.h"

struct DrawCacheEntry {
    DrawCacheEntry *next;
    DrawCacheEntry *prev;
    unsigned char *owner;
    CachePos pos;
    unsigned short clut;
    uint8_t field12;
    uint8_t field13;
};

namespace gex {
inline void invalidate_cache_owner(DrawCacheEntry &entry) {
    if (entry.owner) {
        write_archive_half(entry.owner, 0xffff);
        entry.owner = nullptr;
    }
}
} // namespace gex

constexpr int image_cache_slot_count = 660;
constexpr int palette_cache_4bpp_slot_count = 384;
constexpr int palette_cache_8bpp_slot_count = 64;

extern "C" {
extern DrawCacheEntry gGraphicsDrawCacheClearTableSlot4[image_cache_slot_count];
extern DrawCacheEntry gGraphicsDrawCacheClearTableSlot2[palette_cache_8bpp_slot_count];
extern DrawCacheEntry gGraphicsDrawCacheClearTableSlot3[palette_cache_4bpp_slot_count];
extern DrawCacheEntry gGraphicsImageCacheRecordChainPointer, gGraphicsDrawCacheClearTableSlot5,
    gGraphicsDrawCacheClearTable;
void image_cache_release_draw_entry(char *);
void image_cache_clear_linked_entry(void *);
}
