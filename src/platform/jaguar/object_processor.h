#pragma once

#include "cartridge.h"
#include "render_kernel.h"

namespace gex::jaguar {

struct NativeBitmap {
    const std::uint8_t *pixels{};
    const std::uint8_t *black_mask{};
    std::uint16_t stride{};
    std::uint16_t colors[16]{};
    std::uint8_t depth{2};
    bool transparent{};
    std::uint8_t left_pad{}, right_pad{};
    std::uint8_t bank{};
};

struct ObjectFrame {
    alignas(16) std::uint32_t objects[1025][4]{};
    std::uint32_t first[1024][2]{};
    std::uint16_t palettes[256]{};
    alignas(8) std::uint16_t solids[64][4]{};
    unsigned count{};
};

bool native_bitmap(const JaguarDraw &draw, const JaguarTexturePage *pages, const Cartridge &rom, NativeBitmap &bitmap,
                   unsigned *rejection = nullptr);
inline bool append_bitmap(ObjectFrame &frame, const void *pixels, unsigned stride, unsigned depth, unsigned bank, int x,
                          int y, unsigned width, unsigned height, unsigned display_top, bool transparent, bool repeat) {
    const auto address = reinterpret_cast<std::uintptr_t>(pixels);
    const unsigned per_phrase = depth == 2 ? 16 : 4;
    const unsigned phrase_width = depth == 2 ? width >> 4 : width >> 2;
    if (frame.count == 1024 || !pixels || (address & 7) || (depth != 2 && depth != 4) || !width ||
        (width & (per_phrase - 1)) || !height || height > 1023 || phrase_width > 1023 || stride > 1023 || bank > 15 ||
        x < -2048 || x > 2047 || y < 0 || display_top + unsigned(y) * 2 > 2047)
        return false;
    const auto index = frame.count++;
    const auto next = reinterpret_cast<std::uintptr_t>(frame.objects[index + 1]);
    frame.first[index][0] = frame.objects[index][0] =
        (static_cast<std::uint32_t>(address) << 8) | ((next >> 11) & 2047);
    frame.first[index][1] = frame.objects[index][1] =
        ((next & 2040) << 21) | (height << 14) | ((display_top + y * 2) << 3);
    frame.objects[index][2] = (unsigned(transparent) << 15) | (bank << 9) | (phrase_width >> 4);
    frame.objects[index][3] =
        (phrase_width << 28) | (stride << 18) | (unsigned(!repeat) << 15) | (depth << 12) | (unsigned(x) & 4095);
    return true;
}
void finish_objects(ObjectFrame &frame);
void clear_framebuffer(std::uint16_t *pixels);
void prune_objects_on_dsp(ObjectFrame &frame, const std::uint32_t *coverage, std::uint16_t *prefix);
void finish_objects_on_dsp(ObjectFrame &frame);
void present_objects(ObjectFrame &frame, const std::uint16_t *pixels);

} // namespace gex::jaguar

extern "C" std::uint32_t jaguar_display_top;
