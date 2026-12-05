#include "gex/engine/render_api.h"
#include "gex/platform/renderer.h"

#include <cstring>

extern "C" volatile unsigned gGraphicsFlushCount;

extern "C" void GFX_Flush(void) {
    if (gGraphicsFlushSuppressed)
        return;
    ++gGraphicsFlushCount;
    const int fbWidth = gGraphicsFramebufferWidth;
    if (fbWidth > 320 && !gex_renderer_uses_direct_submission()) {
        const int clipLeft = gGraphicsRenderMode > 0 ? gGraphicsRenderMode : 0;
        const int clipRight =
            (gGraphicsViewportWidth > clipLeft && gGraphicsViewportWidth < fbWidth) ? gGraphicsViewportWidth : fbWidth;
        if (clipLeft > 0 || clipRight < fbWidth) {
            for (int row = 0; row < 240; ++row) {
                auto *line = gFramebufferPtr + row * 1024;
                if (clipLeft > 0)
                    std::memset(line, 0, static_cast<size_t>(clipLeft) * sizeof(*line));
                if (clipRight < fbWidth)
                    std::memset(line + clipRight, 0, static_cast<size_t>(fbWidth - clipRight) * sizeof(*line));
            }
        }
    }
    if (gex_renderer_uses_direct_submission())
        submit_vram_uploads();
    if (gex_renderer_present() && gGraphicsRedrawRequested != 1)
        gex_renderer_clear_framebuffer();
}
