#pragma once

#include <SDL.h>
#include <array>
#include <cmath>

namespace gex::sdl {

struct CircleGeometry {
    explicit CircleGeometry(int count) : segments(count) {
        for (int i = 0; i < count; ++i) {
            const float angle = (2.0f * 3.14159265358979323846f * static_cast<float>(i)) / static_cast<float>(count);
            points[i] = {std::cos(angle), std::sin(angle)};
            const int next = (i + 1) % count;
            filled_indices[i * 3] = 0;
            filled_indices[i * 3 + 1] = i + 1;
            filled_indices[i * 3 + 2] = next + 1;
            const std::array<int, 6> ring{i * 2, i * 2 + 1, next * 2 + 1, i * 2, next * 2 + 1, next * 2};
            for (int j = 0; j < 6; ++j)
                ring_indices[i * 6 + j] = ring[j];
        }
    }
    int segments;
    std::array<SDL_FPoint, 36> points{};
    std::array<int, 108> filled_indices{};
    std::array<int, 216> ring_indices{};
};

inline const CircleGeometry &circle_geometry(int segments) {
    static const CircleGeometry small{28}, normal{32}, large{36};
    return segments == 28 ? small : segments == 36 ? large : normal;
}

} // namespace gex::sdl
