#pragma once

#include "gex/engine/unaligned.h"

namespace gex {
inline void add_path_delta(void *field, int delta, bool reverse) {
    // The retail shift and optional negation wrap before the arithmetic shift.
    const unsigned low = static_cast<unsigned>(reverse ? -delta : delta) & 0x7f;
    const int pixels = static_cast<int>(low ^ 0x40) - 0x40;
    store_native_u32(field, load_native_u32(field) + static_cast<uint32_t>(pixels * 0x10000));
}
} // namespace gex
