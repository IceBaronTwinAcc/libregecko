#pragma once

#include "gex/engine/vram_uploads.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace gex::dc {

// GPU read hazards at native 16x16-texel Morton-block granularity, not pixel storage.
class TextureReadSet {
  public:
    void clear() {
        rows_ = {};
    }

    void include(Rect16 rect) {
        visit(rect, [this](unsigned index, std::uint32_t mask) {
            rows_[index] |= mask;
            return false;
        });
    }

    bool overlaps(Rect16 rect) const {
        return visit(rect, [this](unsigned index, std::uint32_t mask) { return (rows_[index] & mask) != 0; });
    }

    void include_pal4(unsigned page_x, unsigned page_y, const std::uint16_t *u, const std::uint16_t *v) {
        unsigned u0 = 255, u1 = 0, v0 = 255, v1 = 0;
        for (unsigned i = 0; i < 4; ++i) {
            const auto x = std::min<unsigned>(255, u[i]);
            const auto y = std::min<unsigned>(255, v[i]);
            u0 = std::min(u0, x);
            u1 = std::max(u1, x);
            v0 = std::min(v0, y);
            v1 = std::max(v1, y);
        }
        // Include both UV endpoints, even though normal quad edges are inset.
        include({static_cast<short>(page_x * 64 + u0 / 4), static_cast<short>(page_y * 256 + v0),
                 static_cast<short>(u1 / 4 - u0 / 4 + 1), static_cast<short>(v1 - v0 + 1)});
    }

  private:
    template <class Visitor> static bool visit(Rect16 rect, Visitor visitor) {
        if (rect.w <= 0 || rect.h <= 0)
            return false;
        const unsigned x0 = rect.x / 4, x1 = (rect.x + rect.w - 1) / 4;
        const unsigned y0 = rect.y / 16, y1 = (rect.y + rect.h - 1) / 16;
        for (unsigned y = y0; y <= y1; ++y) {
            for (unsigned word = x0 / 32; word <= x1 / 32; ++word) {
                const auto lo = word == x0 / 32 ? x0 & 31u : 0u;
                const auto hi = word == x1 / 32 ? x1 & 31u : 31u;
                if (visitor(y * 8 + word, (~0u << lo) & (~0u >> (31u - hi))))
                    return true;
            }
        }
        return false;
    }

    std::array<std::uint32_t, 32 * 8> rows_{};
};

} // namespace gex::dc
