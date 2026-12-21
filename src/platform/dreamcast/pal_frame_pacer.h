#pragma once

#include <cstdint>

namespace gex::dc {

struct PalFramePacer {
    std::uint32_t field = 0;
    unsigned phase = 0;

    // Three game ticks span five fields: one full frame, then two half/full pairs.
    bool begin(std::uint32_t now) {
        if (now - field > 2u) {
            field = now;
            phase = 0;
        }
        const bool has_half_step = phase != 0;
        field += has_half_step ? 2u : 1u;
        phase = (phase + 1u) % 3u;
        return has_half_step;
    }

    bool waiting(std::uint32_t now) const {
        const auto remaining = field - now;
        return remaining != 0u && remaining <= 2u;
    }
};

} // namespace gex::dc
