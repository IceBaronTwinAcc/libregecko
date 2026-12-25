#pragma once

#include "gex/engine/vram_uploads.h"

// Pixel encoding varies; the four-byte cache header before the colors is always little-endian.
extern "C" {
unsigned short select_tile_clean_one(void *, VramPixelEncoding);
void RezzifyPLUT(void *, VramPixelEncoding);
extern unsigned char *const gObject94OverlayPaletteA, *const gObject94OverlayPaletteB;
extern unsigned char gPaletteOverlayDebugMessage[];
extern unsigned char *gCollisionEffectPalettePointers[4];
}

namespace gex {
inline VramPixelEncoding palette_override_encoding(const void *colors) {
    // Object overrides are native colors except these serialized built-in presets.
    for (const auto *palette : gCollisionEffectPalettePointers)
        if (palette && colors == palette + 4)
            return VramPixelEncoding::little_endian;
    return colors == gObject94OverlayPaletteA || colors == gObject94OverlayPaletteB ||
                   colors == gPaletteOverlayDebugMessage
               ? VramPixelEncoding::little_endian
               : VramPixelEncoding::native;
}
} // namespace gex
