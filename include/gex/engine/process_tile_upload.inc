#include "gex/engine/native_draw_cache.h"
#include "gex/engine/vram_uploads.h"

extern "C" void process_tile_data(void* entry, const void* tileData,
                                           const void* pixels, ptrdiff_t origin,
                                           unsigned int pixelFormat)
{
    auto& cache = *static_cast<DrawCacheEntry*>(entry);
    const auto* tile = static_cast<const unsigned char*>(tileData);
    const auto height = static_cast<unsigned char>((tile[2] + 7u) & 0xf8u);
    Rect16 rect{cache.pos.x, cache.pos.y, 0, tile[3]};
    if (rect.h < 0x20)
        ++rect.y;
    cache.field13 = static_cast<uint8_t>(rect.y);
    switch (pixelFormat) {
    case 1:
        rect.w = height >> 1;
        if (height < 0x20) ++rect.x;
        cache.field12 = static_cast<uint8_t>((rect.x & 0x3f) * 2);
        break;
    case 2:
        rect.w = height;
        if (height < 0xe) rect.x += 2;
        cache.field12 = static_cast<uint8_t>(rect.x & 0x3f);
        break;
    default:
        rect.w = height >> 2;
        if (height < 0x40) ++rect.x;
        cache.field12 = static_cast<uint8_t>((rect.x & 0xff) * 4);
        break;
    }
    cache.clut = ((static_cast<unsigned short>(cache.pos.y) >> 4) & 0x10) |
                 ((static_cast<unsigned short>(cache.pos.x) >> 6) & 0xf) | (pixelFormat << 7);
    const int bits = tile[0] | (tile[1] << 8);
    const int offset = (bits ^ 0x8000) - 0x8000;
    queue_packed_vram_upload(rect, static_cast<const unsigned char*>(pixels) + (offset - origin));
}
