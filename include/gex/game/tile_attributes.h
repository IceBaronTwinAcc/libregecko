#pragma once

#include <cstdint>

namespace gex {

using TileHandler = int (*)(void *, unsigned char *);

struct TileAttribute {
    uint32_t flags;
    uint32_t word1;
    TileHandler handlers[6];
};

} // namespace gex

extern "C" const gex::TileAttribute gex_tile_attributes[];
