#include "gex/engine/image_cache.h"
#include "gex/engine/vram_uploads.h"

extern "C" {
extern int16_t gImageCacheColumnMaxWidth;
void image_cache_evict_overlapping_slots(Rect16 *, int);
}

namespace {
int16_t wrap_half(int32_t value) {
    return static_cast<int16_t>(gex::signed_half_value(static_cast<uint16_t>(value)));
}
} // namespace

extern "C" void image_cache_allocate_texture_rectangle(Rect16 *tile) {
    if (gImageCacheCursor.y <= 0x100 && tile->h + gImageCacheCursor.y > 0x100)
        gImageCacheCursor.y = 0x100;
    if (tile->h + gImageCacheCursor.y > 0x1e0) {
        gImageCacheCursor.x = wrap_half(static_cast<int32_t>(gImageCacheCursor.x) + gImageCacheColumnMaxWidth);
        gImageCacheCursor.y = 0;
        gImageCacheColumnMaxWidth = 0;
    }
    const auto rounded = static_cast<uint32_t>(static_cast<int32_t>(tile->w) + gImageCacheCursor.x - 1) & ~63u;
    if (gex::signed_word_value(rounded) > gImageCacheCursor.x) {
        gImageCacheCursor.x = wrap_half(gex::signed_word_value(rounded));
        gImageCacheCursor.y = 0;
        gImageCacheColumnMaxWidth = 0;
    }
    if (tile->w > gImageCacheColumnMaxWidth)
        gImageCacheColumnMaxWidth = tile->w;
    tile->x = gImageCacheCursor.x;
    tile->y = gImageCacheCursor.y;
    gImageCacheCursor.y = wrap_half(static_cast<int32_t>(gImageCacheCursor.y) + tile->h);
    image_cache_evict_overlapping_slots(tile, 0);
}

extern "C" void image_cache_allocate_packed_texture_rectangle(Rect16 *rect) {
    image_cache_allocate_texture_rectangle(rect);
}
