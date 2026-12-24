#pragma once

#include "gex/engine/unaligned.h"

#include <cstddef>

namespace gex {

// VRAM holds native 16-bit words; indexed texels use the low byte/nibble first.
inline unsigned char vram_byte(const unsigned char *words, std::ptrdiff_t offset) {
    return static_cast<unsigned char>(load_native_u16(words + (offset & ~std::ptrdiff_t{1})) >> ((offset & 1) * 8));
}

} // namespace gex
