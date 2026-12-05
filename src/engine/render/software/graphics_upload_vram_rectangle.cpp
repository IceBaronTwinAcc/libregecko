#include "gex/engine/render_api.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/vram_uploads.h"
#include "gex/engine/archive_file.h"
#include "gex/platform/timer.h"

#include <cstring>

extern "C" void assert_fail(const char *, ...);

namespace {
template <bool Packed> bool upload_pixels(const Rect16 &rect, const void *pixels) {
    constexpr unsigned pitch = 1024, height = 512;
    if (rect.x < 0 || rect.y < 0 || rect.w < 0 || rect.h < 0 ||
        static_cast<unsigned>(rect.x) + static_cast<unsigned>(rect.w) > pitch ||
        static_cast<unsigned>(rect.y) + static_cast<unsigned>(rect.h) > height) {
        assert_fail("Invalid GEX VRAM upload rectangle (%d,%d,%d,%d)\n", rect.x, rect.y, rect.w, rect.h);
        gex_debug_break();
        return false;
    }
    if (!rect.w || !rect.h)
        return true;
    const auto *source = static_cast<const unsigned char *>(pixels);
    for (unsigned row = 0; row < static_cast<unsigned>(rect.h); ++row) {
        auto *destination = gPaletteDataPtr + (static_cast<size_t>(rect.y) + row) * pitch + rect.x;
        for (unsigned column = 0; column < static_cast<unsigned>(rect.w); ++column) {
            destination[column] = Packed ? gex::archive_half(source) : gex::load_native_u16(source);
            source += 2;
        }
    }
    return true;
}
} // namespace

bool gex_software_upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding) {
    if (encoding == VramPixelEncoding::little_endian)
        return upload_pixels<true>(rect, pixels);
    return upload_pixels<false>(rect, pixels);
}

void gex_software_clear_framebuffer() {
    const unsigned width = gGraphicsFramebufferWidth > 320 ? static_cast<unsigned>(gGraphicsFramebufferWidth) : 320u;
    for (unsigned row = 0; row < 240; ++row)
        std::memset(gFramebufferPtr + row * 1024, 0, width * sizeof(*gFramebufferPtr));
}
