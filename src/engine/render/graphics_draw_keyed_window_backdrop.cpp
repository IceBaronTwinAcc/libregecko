#include "gex/engine/render_api.h"
#include "gex/platform/renderer.h"
#include <cstdint>
#include <cstring>
extern "C" {
extern short gGraphicsWindowTransparencyKeys[];
void graphics_draw_keyed_window_backdrop(void) {
    const int width = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
    const int overlayX = (width - 160) / 2;
    if (gex_renderer_uses_direct_submission()) {
        // Convert the 160x21 PS1 BGR555 "Loading..." bitmap directly to Dreamcast ARGB1555 (RGB555 + 1-bit alpha)
        // and hand it to the hardware backend outside PS1 VRAM so CLUT rows y=480..511 are never touched.
        static uint16_t argb1555[160 * 21];
        static bool converted = false;
        if (!converted) {
            const short transparencyKey = gGraphicsWindowTransparencyKeys[0];
            const short *sourcePixel = gGraphicsWindowTransparencyKeys;
            for (int i = 0; i < 160 * 21; ++i) {
                const short px = *sourcePixel++;
                if (px == transparencyKey) {
                    argb1555[i] = 0;
                } else {
                    const uint16_t u = static_cast<uint16_t>(px);
                    argb1555[i] = static_cast<uint16_t>(0x8000u | ((u & 0x001Fu) << 10) | (u & 0x03E0u) |
                                                        ((u >> 10) & 0x001Fu));
                }
            }
            converted = true;
        }
        gex_renderer_draw_rgb555_card(argb1555, 160, 21, overlayX, 109);
        return;
    }
    auto *row = gFramebufferPtr;
    for (int z = 240; z; z--) {
        std::memset(row, 0, static_cast<size_t>(width) * sizeof(*row));
        row += 1024;
    }
    short transparencyKey = gGraphicsWindowTransparencyKeys[0];
    short *sourcePixel = gGraphicsWindowTransparencyKeys;
    auto *destinationPixel = reinterpret_cast<short *>(gFramebufferPtr + 109 * 1024 + overlayX);
    for (int y = 21; y; y--) {
        for (int x = 0; x < 160; x++) {
            if (transparencyKey != *sourcePixel)
                destinationPixel[x] = *sourcePixel;
            sourcePixel++;
        }
        destinationPixel += 1024;
    }
}
}