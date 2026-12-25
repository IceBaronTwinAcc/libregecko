#include "gex/engine/archive_file.h"
#include "gex/engine/color_hsv.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/palette_source.h"

#include <cstdio>
#include <cstring>

extern "C" {
struct alignas(4) TestOverlayPalette {
    unsigned char header[4];
    unsigned char colors[32];
};
static TestOverlayPalette gObject94OverlayPaletteAStorage{{0x00, 0x00, 0xff, 0xff}, {}},
    gObject94OverlayPaletteBStorage{{0x00, 0x00, 0xff, 0xff}, {}};
unsigned char *const gObject94OverlayPaletteA = gObject94OverlayPaletteAStorage.colors;
unsigned char *const gObject94OverlayPaletteB = gObject94OverlayPaletteBStorage.colors;
unsigned char gPaletteOverlayDebugMessage[32]{};
static unsigned char collision_palettes[4][36]{};
unsigned char *gCollisionEffectPalettePointers[4] = {collision_palettes[0], collision_palettes[1],
                                                     collision_palettes[2], collision_palettes[3]};
}

namespace {
uint16_t native_color(const unsigned char *bytes) {
    uint16_t color;
    std::memcpy(&color, bytes, sizeof(color));
    return color;
}
} // namespace

bool test_animated_palette();

int main() {
    unsigned char packed[517]{}, native[517]{};
    auto *source = packed + 5;
    auto *destination = native + 5;
    bool good = test_animated_palette();
    for (unsigned count : {16u, 256u}) {
        std::memset(native, 0xcc, sizeof(native));
        gex::write_archive_word(packed + 1, count == 256 ? 1 : 0);
        for (unsigned i = 0; i < count; ++i)
            gex::write_archive_half(source + i * 2, i == 0 ? 0 : 0x7fff);
        AdjustPlut(source, destination, 0, 0, -100);
        good &= gex::archive_word(native + 1) == (count == 256 ? 0xffffff01u : 0xffffff00u) && native[0] == 0xcc &&
                !native_color(destination) && native_color(destination + 2) == 0x8000 &&
                native_color(destination + (count - 1) * 2) == 0x8000;
        if (count == 16)
            good &= destination[count * 2] == 0xcc;
    }
    gex::write_archive_word(packed + 1, 0);
    gex::write_archive_half(source + 2, 0x001f);
    AdjustPlut(source, destination, 120, 0, 0);
    good &= native_color(destination + 2) == 0x83e0;
    std::memset(native, 0xcc, sizeof(native));
    AdjustPlut(source, destination, 0, 0, 0);
    good &= gex::archive_word(native + 1) == 0xffffff00u && native_color(destination) == 0xcccc;
    AdjustPlut(source, destination, INT32_MAX, INT32_MAX, INT32_MIN);
    good &= native[0] == 0xcc && destination[32] == 0xcc;

    gex::ObjectPalette<32> small{};
    gex::ObjectPalette<256> large{};
    small.reset(false);
    large.reset(true);
    good &= gex::archive_word(small.header) == 0xffffff00u && gex::archive_word(large.header) == 0xffffff01u;
    good &= gex::palette_override_encoding(small.colors) == VramPixelEncoding::native &&
            gex::palette_override_encoding(gObject94OverlayPaletteA) == VramPixelEncoding::little_endian &&
            gex::palette_override_encoding(gObject94OverlayPaletteB) == VramPixelEncoding::little_endian &&
            gex::palette_override_encoding(gPaletteOverlayDebugMessage) == VramPixelEncoding::little_endian;
    for (const auto *palette : gCollisionEffectPalettePointers)
        good &= gex::palette_override_encoding(palette + 4) == VramPixelEncoding::little_endian;
    if (!good)
        std::fputs("Packed-to-native palette adjustment regression\n", stderr);
    return good ? 0 : 1;
}
