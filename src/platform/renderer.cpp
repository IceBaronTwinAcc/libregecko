#include "gex/platform/renderer.h"

#include "gex/engine/perf_overlay.h"
#include "gex/engine/render_api.h"
#include "gex/platform/video.h"

#include <cstring>
#include <algorithm>
#include <vector>

#ifdef GEX_RENDERER_SOFTWARE
bool gex_software_upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding);
void gex_software_clear_framebuffer();
extern "C" void tile_draw_packet_chain(int first_link);
extern "C" void tile_draw_packet_chain_full_step(int first_link);
#endif

extern "C" bool gex_renderer_upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding) {
    if (auto *renderer = gex::active_renderer())
        return renderer->upload_vram(rect, pixels, encoding);
#ifdef GEX_RENDERER_SOFTWARE
    return gex_software_upload_vram(rect, pixels, encoding);
#else
    return false;
#endif
}

extern "C" void gex_renderer_reset_vram(void) {
    if (auto *renderer = gex::active_renderer())
        renderer->reset_vram();
}

extern "C" void gex_renderer_submit_packets(int first_link) {
    if (auto *renderer = gex::active_renderer()) {
        renderer->submit_packet_chain(first_link);
        return;
    }
#ifdef GEX_RENDERER_SOFTWARE
    tile_draw_packet_chain(first_link);
#endif
}

extern "C" void gex_renderer_submit_packets_full_step(int first_link) {
    if (auto *renderer = gex::active_renderer()) {
        renderer->submit_packet_chain_full_step(first_link);
        return;
    }
#ifdef GEX_RENDERER_SOFTWARE
    tile_draw_packet_chain_full_step(first_link);
#endif
}

extern "C" void gex_renderer_clear_framebuffer(void) {
    if (auto *renderer = gex::active_renderer()) {
        renderer->clear_framebuffer();
        return;
    }
#ifdef GEX_RENDERER_SOFTWARE
    gex_software_clear_framebuffer();
#endif
}

extern "C" int gex_renderer_present_half_step(void) {
    if (auto *renderer = gex::active_renderer()) {
        const int fbWidth = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
        const int clipLeft = gGraphicsRenderMode > 0 ? gGraphicsRenderMode : 0;
        const int clipRight =
            gGraphicsViewportWidth > 0 && gGraphicsViewportWidth < fbWidth ? gGraphicsViewportWidth : fbWidth;
        renderer->set_viewport({fbWidth, 224, clipLeft, clipRight, gGraphicsRedrawRequested == 2});
        return renderer->present_half_step();
    }
    return 0;
}

namespace {
const uint32_t *g_sw_backdrop_pixels = nullptr;
int g_sw_backdrop_w = 0;
int g_sw_backdrop_h = 0;
bool g_sw_backdrop_active = false;
bool g_last_present_ok = true;
#ifdef GEX_RENDERER_SOFTWARE
constexpr int kPauseHeight = 240;
constexpr int kFramebufferPitch = 1024;
std::vector<uint16_t> g_pause_pixels;
int g_pause_width;
unsigned g_pause_overlay_alpha;
unsigned g_pause_overlay_brightness;

void composite_pause_gameplay(int width) {
    const unsigned alpha = g_pause_overlay_alpha;
    if (!alpha || g_pause_pixels.empty())
        return;
    const int overlap = std::min(width, g_pause_width);
    const int left = (width - overlap) / 2;
    const unsigned menu_alpha = 256 - alpha;
    const bool dim_overlay = g_pause_overlay_brightness == 128;
    for (int y = 0; y < kPauseHeight; ++y) {
        const auto *src = g_pause_pixels.data() + y * g_pause_width + (g_pause_width - overlap) / 2;
        auto *dst = gFramebufferPtr + y * kFramebufferPitch;
        for (int x = 0; x < width; ++x) {
            unsigned overlay = x >= left && x < left + overlap ? src[x - left] : 0;
            if (dim_overlay)
                overlay = (overlay & 0x7bdeu) >> 1;
            const unsigned menu = dst[x];
            if (menu == overlay)
                continue;
            unsigned blended = 0;
            for (unsigned shift : {0u, 5u, 10u}) {
                const unsigned sum = ((overlay >> shift) & 31u) * alpha + ((menu >> shift) & 31u) * menu_alpha;
                blended |= (sum >> 8) << shift;
            }
            dst[x] = static_cast<uint16_t>(blended);
        }
    }
}
#endif
} // namespace

extern "C" void gex_renderer_capture_pause_backdrop(void) {
    if (auto *renderer = gex::active_renderer()) {
        renderer->capture_pause_backdrop();
        return;
    }
#ifdef GEX_RENDERER_SOFTWARE
    g_pause_width = std::max(gGraphicsFramebufferWidth, 320);
    g_pause_pixels.resize(g_pause_width * kPauseHeight);
    for (int y = 0; y < kPauseHeight; ++y)
        std::copy_n(gFramebufferPtr + y * kFramebufferPitch, g_pause_width, g_pause_pixels.data() + y * g_pause_width);
#endif
}

extern "C" void gex_renderer_restore_pause_backdrop(unsigned brightness, unsigned overlay_alpha,
                                                    unsigned overlay_brightness) {
    if (auto *renderer = gex::active_renderer()) {
        renderer->restore_pause_backdrop(brightness, overlay_alpha, overlay_brightness);
        return;
    }
#ifdef GEX_RENDERER_SOFTWARE
    g_pause_overlay_alpha = overlay_alpha;
    g_pause_overlay_brightness = overlay_brightness;
    if (g_pause_pixels.empty())
        return;
    const int width = std::max(gGraphicsFramebufferWidth, 320);
    const int overlap = std::min(width, g_pause_width);
    for (int y = 0; y < kPauseHeight; ++y) {
        auto *dst = gFramebufferPtr + y * kFramebufferPitch;
        if (!brightness || width > overlap)
            std::fill_n(dst, width, 0);
        if (!brightness)
            continue;
        const auto *src = g_pause_pixels.data() + y * g_pause_width + (g_pause_width - overlap) / 2;
        dst += (width - overlap) / 2;
        if (brightness == 128) {
            for (int x = 0; x < overlap; ++x)
                dst[x] = (src[x] & 0x7bdeu) >> 1;
        } else {
            for (int x = 0; x < overlap; ++x) {
                const unsigned pixel = src[x];
                const unsigned r = ((pixel & 31u) * brightness) >> 8;
                const unsigned g = (((pixel >> 5) & 31u) * brightness) >> 8;
                const unsigned b = (((pixel >> 10) & 31u) * brightness) >> 8;
                dst[x] = r | (g << 5) | (b << 10);
            }
        }
    }
#else
    (void)brightness;
    (void)overlay_alpha;
    (void)overlay_brightness;
#endif
}

extern "C" void gex_renderer_release_pause_backdrop(void) {
    if (auto *renderer = gex::active_renderer())
        renderer->release_pause_backdrop();
#ifdef GEX_RENDERER_SOFTWARE
    g_pause_pixels.clear();
    g_pause_overlay_alpha = 0;
    g_pause_overlay_brightness = 256;
#endif
}

extern "C" bool gex_renderer_last_present_ok(void) {
    return g_last_present_ok;
}

extern "C" void gex_renderer_draw_rgb32_backdrop(const uint32_t *pixels, int width, int height, bool upload) {
    if (auto *renderer = gex::detail::direct_renderer_for_draw()) {
        renderer->draw_rgb32_backdrop(pixels, width, height, upload);
        return;
    }
    if (auto *renderer = gex::active_renderer()) {
        renderer->draw_rgb32_backdrop(pixels, width, height, upload);
    }
    g_sw_backdrop_pixels = pixels;
    g_sw_backdrop_w = width;
    g_sw_backdrop_h = height;
    g_sw_backdrop_active = (pixels != nullptr && width > 0 && height > 0);
    gGraphicsFrameRedrawPending = 1;
}

extern "C" void gex_renderer_clear_rgb32_backdrop(void) {
    if (auto *renderer = gex::active_renderer())
        renderer->clear_rgb32_backdrop();
    g_sw_backdrop_pixels = nullptr;
    g_sw_backdrop_w = 0;
    g_sw_backdrop_h = 0;
    g_sw_backdrop_active = false;
}

extern "C" void gex_renderer_draw_rgb555_card(const uint16_t *argb1555, int width, int height, int dst_x, int dst_y) {
    if (auto *renderer = gex::active_renderer()) {
        gex::detail::end_direct_frame();
        renderer->draw_rgb555_card(argb1555, width, height, dst_x, dst_y);
    }
}

extern "C" int gex_renderer_present(void) {
    if (auto *renderer = gex::active_renderer()) {
        const int fbWidth = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
        const int clipLeft = gGraphicsRenderMode > 0 ? gGraphicsRenderMode : 0;
        const int clipRight =
            gGraphicsViewportWidth > 0 && gGraphicsViewportWidth < fbWidth ? gGraphicsViewportWidth : fbWidth;
        renderer->set_viewport({fbWidth, 224, clipLeft, clipRight, gGraphicsRedrawRequested == 2});
        const int ok = renderer->present();
        g_last_present_ok = (ok != 0);
        return ok;
    }

#ifdef GEX_RENDERER_SOFTWARE
    if (g_sw_backdrop_active && g_sw_backdrop_pixels && g_sw_backdrop_w == 320 && g_sw_backdrop_h == 240) {
        static uint32_t composited[320 * 240];
        const unsigned fr = gPaletteFadeInitialBlue >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialBlue) * 2u;
        const unsigned fg =
            gPaletteFadeInitialGreen >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialGreen) * 2u;
        const unsigned fb = gPaletteFadeInitialRed >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialRed) * 2u;
        const int xOff = gGraphicsFramebufferWidth > 320 ? (gGraphicsFramebufferWidth - 320) / 2 : 0;
        for (int y = 0; y < 240; ++y) {
            const uint32_t *bgRow = g_sw_backdrop_pixels + y * 320;
            const uint16_t *uiRow = gFramebufferPtr + y * 1024 + xOff;
            uint32_t *dstRow = composited + y * 320;
            for (int x = 0; x < 320; ++x) {
                const uint16_t ui = uiRow[x];
                if (ui != 0) {
                    dstRow[x] = 0xFF000000u | gex::frame_rgb(ui);
                } else {
                    const uint32_t p = bgRow[x];
                    const unsigned r = (((p >> 16) & 0xFFu) * fr) >> 8;
                    const unsigned g = (((p >> 8) & 0xFFu) * fg) >> 8;
                    const unsigned b = ((p & 0xFFu) * fb) >> 8;
                    dstRow[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
                }
            }
        }
        gex::perf_overlay_on_frame();
        gex::perf_overlay_draw_rgb32(composited, 320, 240, 320);
        const int ok = gex_present_rgb32_frame(composited, 320, 240) ? 1 : 0;
        g_last_present_ok = (ok != 0);
        return ok;
    }
    const unsigned width = gGraphicsFramebufferWidth > 320 ? static_cast<unsigned>(gGraphicsFramebufferWidth) : 320u;
    if (gGraphicsRedrawRequested == 2) {
        constexpr unsigned pitch = 1024;
        for (unsigned row = 0; row < 224; ++row)
            std::memcpy(gFramebufferPtr + (row + 8) * pitch, gFramebufferPtr + (row + 248) * pitch,
                        width * sizeof(*gFramebufferPtr));
    } else if (width > 320 && (gGraphicsRenderMode > 0 || gGraphicsViewportWidth < static_cast<int>(width))) {
        constexpr unsigned pitch = 1024;
        const unsigned left = gGraphicsRenderMode > 0 ? static_cast<unsigned>(gGraphicsRenderMode) : 0u;
        const unsigned right = gGraphicsViewportWidth > 0 && static_cast<unsigned>(gGraphicsViewportWidth) < width
                                   ? static_cast<unsigned>(gGraphicsViewportWidth)
                                   : width;
        for (unsigned row = 0; row < 224; ++row) {
            auto *dst = gFramebufferPtr + (row + 8) * pitch;
            if (left > 0)
                std::memset(dst, 0, left * sizeof(*dst));
            if (right < width)
                std::memset(dst + right, 0, (width - right) * sizeof(*dst));
        }
    }
    composite_pause_gameplay(static_cast<int>(width));
    gex::perf_overlay_on_frame();
    gex::perf_overlay_draw_rgb555(gFramebufferPtr + 8 * 1024, static_cast<int>(width), 224, 1024);
    return gex_present_frame_sized(gFramebufferPtr + 8 * 1024, static_cast<int>(width));
#else
    return 0;
#endif
}
