#ifndef GEX_ENGINE_DRAW_CACHE_H
#define GEX_ENGINE_DRAW_CACHE_H

#include <cstdint>

#include "gex/engine/native_draw_cache.h"

#if INTPTR_MAX == INT32_MAX
static_assert(sizeof(DrawCacheEntry) == 20, "recovered x86 cache entry layout");
#endif

#endif
