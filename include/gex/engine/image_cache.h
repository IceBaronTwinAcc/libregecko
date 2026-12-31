#pragma once

#include "gex/engine/fixed_arithmetic.h"
#include "gex/engine/cache_tag.h"

struct CachePos {
    int16_t x;
    int16_t y;
};

extern "C" CachePos gImageCacheCursor;

struct Rect16;
struct Glob;

struct ImageCacheEntry {
    int32_t id;
    CachePos pos;
};

constexpr int terrain_texture_count = 700;
constexpr int object_texture_count = 1000;

namespace gex {
inline void set_image_cache_material(ImageCacheEntry &cache, uint32_t bank) {
    const uint32_t x = static_cast<uint16_t>(cache.pos.x);
    const uint32_t y = static_cast<uint16_t>(cache.pos.y);
    const auto material = ((x >> 6) & 15u) | ((y & 0x100u) >> 4) | (bank << 7);
    const auto u = bank == 1 ? (x & 63u) * 2 : bank == 2 ? x & 63u : x * 4u;
    cache.id = signed_word_value(material | ((u & 255u) << 16) | ((y & 255u) << 24));
}
} // namespace gex

extern "C" {
extern ImageCacheEntry rm_texture_cache_entries[terrain_texture_count], gob_texture_cache_cursor[object_texture_count];
extern ImageCacheEntry *gGraphicsRmTextureCacheEntries;
extern ImageCacheEntry *gGobTextureCacheEntries;
extern int rm_texture_cache_slot_count, gob_texture_cache_slot_count;
void gob_resolve_extra_texture_materials(unsigned char *);
void rm_resolve_extra_texture_material(unsigned char *);
void image_cache_evict_overlapping_slots(Rect16 *cache, int initialise);
void image_cache_release_level_object_entries(Glob *glob);
}
