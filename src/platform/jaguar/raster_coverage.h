#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace gex::jaguar {
struct RasterCoverage {
    // The GPU needs longword alignment; the 68000 ABI only guarantees word alignment.
    alignas(4) std::uint32_t actual[224]{};
#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
    alignas(4) std::uint32_t active[224]{}, pending[224]{};
    bool pending_pixels = false;
#endif

    void begin() {
#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
        std::memcpy(active, actual, sizeof(active));
        std::fill_n(pending, 224, 0);
        pending_pixels = false;
#endif
        std::fill_n(actual, 224, 0);
    }

    void cover(unsigned y, std::uint32_t mask) {
#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
        const auto added = mask & ~active[y];
        pending[y] |= added;
        pending_pixels |= added != 0;
#endif
        actual[y] |= mask;
    }

#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
    bool has_active() const {
        return std::any_of(active, active + 224, [](auto row) { return row != 0; });
    }
#endif
};
} // namespace gex::jaguar
