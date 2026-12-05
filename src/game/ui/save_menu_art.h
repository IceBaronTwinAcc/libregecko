#pragma once

#include <cstdint>

namespace gex::save_art {

constexpr int kWidth = 320;
constexpr int kHeight = 240;

struct Patch {
    int x;
    int y;
    int w;
    int h;
    const std::uint8_t *rgb;
};

extern const std::uint8_t kBaseRgb[kWidth * kHeight * 3];
extern const Patch kLedPatches[3];
extern const Patch kButtonPatches[10];

} // namespace gex::save_art
