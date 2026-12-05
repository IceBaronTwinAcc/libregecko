#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include "gex/engine/archive_file.h"

namespace gex {

constexpr int vram_pitch = 1024;
constexpr int vram_height = 512;
constexpr int draw_packet_words = (0x47edb0 - 0x46dc40) / sizeof(int);
extern std::array<std::uint16_t, vram_pitch * vram_height> vram;
#ifndef GEX_NO_SOFTWARE_FRAMEBUFFER
extern std::array<std::uint16_t, vram_pitch * vram_height> framebuffer;
#endif
extern int draw_packets[draw_packet_words];

template <unsigned ColorCount> struct ObjectPalette {
    unsigned char header[4];
    std::uint16_t colors[ColorCount];

    void reset(bool large) {
        write_archive_word(header, large ? 0xffffff01u : 0xffffff00u);
    }
};
static_assert(offsetof(ObjectPalette<32>, colors) == 4 && offsetof(ObjectPalette<256>, colors) == 4,
              "retail palette header must precede the colors");
extern ObjectPalette<32> bossRedPalette;
extern ObjectPalette<256> animatedObjectPalette;

} // namespace gex
