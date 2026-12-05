#pragma once

#include "gex/engine/vram_uploads.h"

// Pixel encoding varies; the four-byte cache header before the colors is always little-endian.
extern "C" {
unsigned short select_tile_clean_one(void *, VramPixelEncoding);
unsigned short select_tile_clean_one(void *, VramPixelEncoding);
extern const unsigned char gObject94OverlayPaletteA[], gObject94OverlayPaletteB[];
}

namespace gex {
inline VramPixelEncoding palette_override_encoding(const void *colors) {
    // Object overrides are native colors except these serialized built-in presets.
    return colors == gObject94OverlayPaletteA || colors == gObject94OverlayPaletteB ? VramPixelEncoding::little_endian
                                                                                    : VramPixelEncoding::native;
}
} // namespace gex
