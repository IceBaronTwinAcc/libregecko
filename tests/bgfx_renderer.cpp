#include "../src/platform/bgfx/renderer.h"
#include "gex/engine/render_api.h"
#include "gex/engine/perf_overlay.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/graphics_storage.h"
#include "gex/game/settings.h"
#include "gex/platform/pixel_scaler.h"
#include "gex/platform/timer.h"

#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

extern "C" {
int graphics_init_vram_and_modulation_table();
void inner_graphics_tiles(void *);
extern int gTimerCurrentFrameCount;
int CEL_PresentInterpolatedHalfStep();
int UpdateTimer();
}

namespace {
#ifdef __ANDROID__
std::atomic<unsigned> entered_background{}, returned_foreground{};
int SDLCALL watch_lifecycle(void *, SDL_Event *event) {
    if (event->type == SDL_APP_WILLENTERBACKGROUND)
        ++entered_background;
    else if (event->type == SDL_APP_DIDENTERFOREGROUND && entered_background > returned_foreground)
        ++returned_foreground;
    return 1;
}
#endif
bool compare(gex::BgfxRenderer &renderer, const std::vector<std::uint32_t> &expected, int width, int height,
             const char *name) {
    std::vector<std::uint32_t> actual;
    int w{}, h{};
    if (!renderer.read_pixels(actual, w, h) || w != width || h != height) {
        std::fprintf(stderr, "%s: readback failed or dimensions %dx%d != %dx%d\n", name, w, h, width, height);
#ifdef __ANDROID__
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s: readback failed or dimensions %dx%d != %dx%d", name, w, h,
                     width, height);
#endif
        return false;
    }
    unsigned errors = 0;
    for (std::size_t i = 0; i < expected.size(); ++i)
        if (actual[i] != (expected[i] | 0xff000000u)) {
            if (errors++ < 5) {
                std::fprintf(stderr, "%s (%zu,%zu): %08x != %08x\n", name, i % width, i / width, actual[i],
                             expected[i] | 0xff000000u);
#ifdef __ANDROID__
                SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s (%zu,%zu): %08x != %08x", name, i % width, i / width,
                             actual[i], expected[i] | 0xff000000u);
#endif
            }
        }
    return errors == 0;
}

std::vector<std::uint32_t> software_pixels() {
    std::vector<std::uint32_t> output(320 * 224);
    for (int y = 0; y < 224; ++y)
        for (int x = 0; x < 320; ++x)
            output[y * 320 + x] = 0xff000000u | gex::frame_rgb(gex::framebuffer[y * gex::vram_pitch + x]);
    return output;
}
} // namespace

int main(int argc, char **argv) {
    SDL_SetMainReady();
    const auto requested_api =
        argc > 1 ? static_cast<gex::GraphicsApi>(std::atoi(argv[1])) : gex::GraphicsApi::automatic;
    if (argc > 2 && (std::strcmp(argv[2], "--window") == 0 || std::strcmp(argv[2], "--software-fallback") == 0 ||
                     std::strcmp(argv[2], "--pacing") == 0)) {
        auto *settings = gex_settings_mut();
        settings->output_mode = GEX_OUTPUT_WINDOWED;
        settings->windowed_scale = 1;
        settings->renderer_api = static_cast<int>(requested_api);
        auto display = gex::VideoWindow::create();
        const auto active = gex::active_graphics_api();
        const auto expected =
            std::strcmp(argv[2], "--software-fallback") == 0 ? gex::GraphicsApi::software : requested_api;
        bool ok = display && active == expected;
        std::printf("SDL video driver: %s\nGraphics API: %s\n", SDL_GetCurrentVideoDriver(),
                    gex::graphics_api_name(active));
        if (std::strcmp(argv[2], "--pacing") == 0) {
            auto *renderer = gex::active_renderer();
            if (!display || !renderer)
                return 1;
            settings->framerate_60 = 1;
            gGraphicsRedrawRequested = gGraphicsFlushSuppressed = 0;
            renderer->set_viewport({320, 224, 0, 320, false});
            renderer->begin_frame();
            renderer->draw_solid_rect({0, 0, 320, 224, 248, 0, 0, 0, false});
            ok &= renderer->present() != 0;
            for (int vsync : {0, 1}) {
                display->set_vsync(vsync);
                gTimerCurrentFrameCount = gex_milliseconds();
                const auto initial = static_cast<unsigned>(gTimerCurrentFrameCount);
                const auto start = SDL_GetTicks64();
                unsigned half_steps{};
                for (unsigned tick = 0; tick < 30; ++tick) {
                    half_steps += CEL_PresentInterpolatedHalfStep() != 0;
                    ok &= UpdateTimer() != 0;
                    renderer->begin_frame();
                    renderer->draw_solid_rect({0, 0, 320, 224, 248, 0, 0, 0, false});
                    ok &= renderer->present() != 0;
                }
                const auto elapsed = SDL_GetTicks64() - start;
                const auto scheduled = static_cast<unsigned>(gTimerCurrentFrameCount) - initial;
                std::printf("30 simulation ticks, %u midpoint presentations, VSync %d: %llu ms, clock %u ms\n",
                            half_steps, vsync, static_cast<unsigned long long>(elapsed), scheduled);
                // Missed GPU deadlines can rebase the clock forward, never shorten a simulation tick.
                ok &= half_steps > 0 && scheduled >= 1000 && elapsed >= 950 && elapsed < 2000;
            }
            display.reset();
            std::printf("bgfx game pacing: %s\n", ok ? "PASS" : "FAIL");
            return ok ? 0 : 1;
        }
        settings->renderer_api = static_cast<int>(active == gex::GraphicsApi::software ? gex::GraphicsApi::vulkan
                                                                                       : gex::GraphicsApi::software);
        gex_settings_apply_video();
        ok &= gex::active_graphics_api() == active;
        if (display) {
            ok &= display->present({gex::framebuffer.data(), gex::vram_pitch, 320});
            display->set_windowed_scale(2);
            display->set_vsync(0);
            ok &= display->pump() && display->present({gex::framebuffer.data(), gex::vram_pitch, 320});
            display->set_windowed_scale(1);
            display->set_vsync(1);
            ok &= display->pump() && display->present({gex::framebuffer.data(), gex::vram_pitch, 320});
        }
        display.reset();
        std::printf("bgfx window startup: %s\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    }
#ifdef __ANDROID__
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_EXTERNAL_CONTEXT, "1", SDL_HINT_OVERRIDE);
#endif
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        return 1;
    auto *window = SDL_CreateWindow("bgfx test", 0, 0, 320, 224, SDL_WINDOW_HIDDEN);
    if (!window)
        return 1;
    auto renderer = gex::BgfxRenderer::create(window, requested_api);
    if (!renderer) {
        std::fputs("bgfx initialization failed\n", stderr);
#ifdef __ANDROID__
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "bgfx initialization failed: %s", SDL_GetError());
#endif
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    renderer->configure(GEX_SCALING_NEAREST, GEX_UPSCALE_NONE, GEX_IMAGE_FIT_FIT, 0, 0);
    std::printf("Graphics API: %s\n", gex::graphics_api_name(renderer->graphics_api()));
#ifdef __ANDROID__
    SDL_Log("Graphics API: %s", gex::graphics_api_name(renderer->graphics_api()));
#endif
    renderer->set_viewport({320, 224, 0, 320, false});
    bool ok = graphics_init_vram_and_modulation_table() != 0;
    if (requested_api != gex::GraphicsApi::automatic)
        ok &= requested_api == renderer->graphics_api();
    gFramebufferPtr = gex::framebuffer.data();
    gGraphicsRenderMode = gGraphicsTilePixelSize = 0;
    gGraphicsViewportWidth = gGraphicsFramebufferWidth = 320;
    gGraphicsViewportHeight = gGraphicsFramebufferHeight = 224;

    for (unsigned opacity : {255u, 129u, 0u}) {
        renderer->begin_frame();
        std::fill(gex::framebuffer.begin(), gex::framebuffer.end(), 0);
        gex::SolidRectCommand rect{0, 248, 120, 32, gex::kOpcodeSolidRect, 0, 0, 320, 224};
        inner_graphics_tiles(&rect);
        renderer->draw_solid_rect({0, 0, 320, 224, 248, 120, 32, 0, false});
        gex::AlphaRectCommand alpha{{0, 40, 248, 152, gex::kOpcodeAlphaRect, -2, 8, 40, 25}, opacity};
        inner_graphics_tiles(&alpha);
        renderer->draw_solid_rect({-2, 8, 40, 25, 40, 248, 152, 0, false, static_cast<std::uint8_t>(opacity)});
        gex::SolidRectCommand semi{0, 248, 0, 248, gex::kOpcodeSolidRect | 2, 12, 12, 15, 15};
        inner_graphics_tiles(&semi);
        renderer->draw_solid_rect({12, 12, 15, 15, 248, 0, 248, 0, true});
        ok &= renderer->present() != 0;
        ok &= compare(*renderer, software_pixels(), 320, 224, "rectangles, alpha, clipping, order");
    }
    renderer->capture_pause_backdrop();
    renderer->restore_pause_backdrop(128, 96, 128);
    renderer->begin_frame();
    renderer->draw_solid_rect({10, 10, 30, 20, 248, 248, 248, 0, false});
    ok &= renderer->present() != 0;
    std::vector<std::uint32_t> pause_expected(320 * 224);
    for (int y = 0; y < 224; ++y)
        for (int x = 0; x < 320; ++x) {
            const unsigned overlay = (gex::framebuffer[y * gex::vram_pitch + x] & 0x7bdeu) >> 1;
            const unsigned menu = x >= 10 && x < 40 && y >= 10 && y < 30 ? 0x7fff : overlay;
            unsigned blended = 0;
            for (unsigned shift : {0u, 5u, 10u})
                blended |= (((menu >> shift & 31) * 160 + (overlay >> shift & 31) * 96) >> 8) << shift;
            pause_expected[y * 320 + x] = 0xff000000u | gex::frame_rgb(blended);
        }
    ok &= compare(*renderer, pause_expected, 320, 224, "pause brightness and overlay");
    std::vector<std::uint32_t> paused;
    int paused_width{}, paused_height{};
    ok &= renderer->read_pixels(paused, paused_width, paused_height);
    renderer->set_viewport({320, 224, 0, 320, true});
    renderer->begin_frame();
    ok &= renderer->present() != 0;
    ok &= compare(*renderer, paused, 320, 224, "freeze frame");
    renderer->suspend();
    ok &= !renderer->repaint();
    renderer->suspend();
    ok &= renderer->resume();
    ok &= compare(*renderer, paused, 320, 224, "suspend/resume during pause/freeze");
#ifdef __EMSCRIPTEN__
    EM_ASM({
        const context = Module.canvas.getContext("webgl2");
        const extension = context.getExtension("WEBGL_lose_context");
        extension.loseContext();
        setTimeout(extension.restoreContext.bind(extension), 50);
    });
    emscripten_sleep(250);
    ok &= renderer->present() != 0;
    ok &= compare(*renderer, paused, 320, 224, "context restoration during pause/freeze");
#endif
    renderer->release_pause_backdrop();
    renderer->set_viewport({320, 224, 0, 320, false});

    std::vector<std::uint32_t> backdrop(320 * 240, 0x0025476b);
    gPaletteFadeInitialBlue = gPaletteFadeInitialGreen = gPaletteFadeInitialRed = 128;
    renderer->draw_rgb32_backdrop(backdrop.data(), 320, 240, true);
    renderer->begin_frame();
    renderer->draw_solid_rect({5, 5, 8, 8, 248, 0, 0, 0, false});
    ok &= renderer->present() != 0;
    for (int y = 5; y < 13; ++y)
        for (int x = 5; x < 13; ++x)
            backdrop[y * 320 + x] = 0x00ff0000;
    ok &= compare(*renderer, backdrop, 320, 240, "RGB32 backdrop and RGB555 composition");
    renderer->clear_rgb32_backdrop();
    const std::uint16_t card[]{0x801f, 0xfc00};
    renderer->draw_rgb555_card(card, 2, 1, -1, 239);
    std::fill(backdrop.begin(), backdrop.end(), 0);
    backdrop[239 * 320] = 0x000000ff;
    ok &= compare(*renderer, backdrop, 320, 240, "standalone loading card");
    renderer->suspend();
    ok &= renderer->resume();
    ok &= compare(*renderer, backdrop, 320, 240, "loading card recovery");

    const std::uint16_t palette[]{0, 0x001f, 0x03e0, 0x7c00, 0x8000, 0x801f, 0x83e0, 0xfc00};
    std::copy(std::begin(palette), std::end(palette), gex::vram.begin() + 480 * gex::vram_pitch);
    std::uint8_t unaligned[17]{};
    for (unsigned i = 0; i < 8; ++i) {
        unaligned[i * 2 + 1] = palette[i];
        unaligned[i * 2 + 2] = palette[i] >> 8;
    }
    ok &= renderer->upload_vram({0, 480, 8, 1}, unaligned + 1, VramPixelEncoding::little_endian);
    std::fill(std::begin(unaligned), std::end(unaligned), 0);
    for (unsigned depth : {0u, 1u, 2u})
        for (bool semi : {false, true}) {
            std::uint16_t texture[]{0x4321, 0x0765, 0x0201, 0x0403, 0x0605, 0x0007, 0x8000, 0};
            if (depth == 1)
                std::copy(texture + 2, texture + 6, texture);
            if (depth == 2)
                std::copy(std::begin(palette), std::end(palette), texture);
            std::copy(std::begin(texture), std::end(texture), gex::vram.begin() + 256);
            ok &= renderer->upload_vram({256, 0, 8, 1}, texture, VramPixelEncoding::native);
            renderer->begin_frame();
            std::fill(gex::framebuffer.begin(), gex::framebuffer.end(), 0);
            gex::SolidRectCommand bg{0, 96, 48, 184, gex::kOpcodeSolidRect, 0, 0, 320, 224};
            inner_graphics_tiles(&bg);
            renderer->draw_solid_rect({0, 0, 320, 224, 96, 48, 184, 0, false});
            gex::DrawModeCommand mode{0, static_cast<std::uint16_t>(4 | (depth << 7)), 0, gex::kOpcodeDrawMode, 0};
            inner_graphics_tiles(&mode);
            gex::SpriteCommand sprite{0, 112, 136, 168, static_cast<std::uint8_t>(gex::kOpcodeSprite | (semi ? 2 : 0)),
                                      8, 12,  0,   0,   480 * 64,
                                      8, 1};
            inner_graphics_tiles(&sprite);
            renderer->draw_sprite({8, 12, 8, 1, 0, 0, mode.mode, sprite.clut, 112, 136, 168, 0, semi, true});
            gex::TexturedQuadCommand quad{};
            quad.red = 112;
            quad.green = 136;
            quad.blue = 168;
            quad.opcode = gex::kOpcodeTexturedQuad | (semi ? 2 : 0);
            quad.x0 = quad.x2 = 40;
            quad.x1 = quad.x3 = 56;
            quad.y0 = quad.y1 = 30;
            quad.y2 = quad.y3 = 32;
            quad.u1 = quad.u3 = 8;
            quad.v2 = quad.v3 = 1;
            quad.clut = sprite.clut;
            quad.tpage = mode.mode;
            inner_graphics_tiles(&quad);
            renderer->draw_textured_quad({{40, 56, 40, 56},
                                          {30, 30, 32, 32},
                                          {0, 8, 0, 8},
                                          {0, 0, 1, 1},
                                          mode.mode,
                                          sprite.clut,
                                          112,
                                          136,
                                          168,
                                          0,
                                          semi});
            quad.x0 = quad.x2 = 80;
            quad.x1 = quad.x3 = 96;
            quad.opacity = 129;
            inner_graphics_tiles(&quad);
            renderer->draw_textured_quad({{80, 96, 80, 96},
                                          {30, 30, 32, 32},
                                          {0, 8, 0, 8},
                                          {0, 0, 1, 1},
                                          mode.mode,
                                          sprite.clut,
                                          112,
                                          136,
                                          168,
                                          0,
                                          semi,
                                          0,
                                          0,
                                          129});
            quad.x0 = 120;
            quad.x1 = 136;
            quad.x2 = 116;
            quad.x3 = 132;
            quad.y0 = 50;
            quad.y1 = 52;
            quad.y2 = 56;
            quad.y3 = 58;
            quad.opacity = 0;
            inner_graphics_tiles(&quad);
            renderer->draw_textured_quad({{120, 136, 116, 132},
                                          {50, 52, 56, 58},
                                          {0, 8, 0, 8},
                                          {0, 0, 1, 1},
                                          mode.mode,
                                          sprite.clut,
                                          112,
                                          136,
                                          168,
                                          0,
                                          semi});
            for (unsigned flip : {1u, 2u, 3u}) {
                const int left = 160 + flip * 24;
                quad.x0 = quad.x2 = left + (flip & 1 ? 16 : 0);
                quad.x1 = quad.x3 = left + (flip & 1 ? 0 : 16);
                quad.y0 = quad.y1 = 70 + (flip & 2 ? 2 : 0);
                quad.y2 = quad.y3 = 70 + (flip & 2 ? 0 : 2);
                inner_graphics_tiles(&quad);
                renderer->draw_textured_quad({{quad.x0, quad.x1, quad.x2, quad.x3},
                                              {quad.y0, quad.y1, quad.y2, quad.y3},
                                              {0, 8, 0, 8},
                                              {0, 0, 1, 1},
                                              mode.mode,
                                              sprite.clut,
                                              112,
                                              136,
                                              168,
                                              0,
                                              semi});
            }
            ok &= renderer->present() != 0;
            ok &= compare(*renderer, software_pixels(), 320, 224, "4/8/16-bit sprites and STP");
        }

    const auto textured_frame = software_pixels();
    renderer->set_viewport({320, 224, 0, 320, true});
    renderer->begin_frame();
    const std::uint16_t cleared_texture[16]{};
    ok &= renderer->upload_vram({256, 0, 8, 2}, cleared_texture, VramPixelEncoding::native);
    renderer->suspend();
    ok &= renderer->resume();
    ok &= compare(*renderer, textured_frame, 320, 224, "frozen texture survives pending VRAM updates");
    renderer->set_viewport({320, 224, 0, 320, false});
    renderer->begin_frame();
    renderer->draw_solid_rect({0, 0, 320, 224, 0, 0, 248, 0, false});
    renderer->draw_sprite({8, 8, 8, 2, 0, 0, 260, 0, 128, 128, 128, 0, false, true});
    ok &= renderer->present() != 0;
    ok &= compare(*renderer, std::vector<std::uint32_t>(320 * 224, 0xff0000ffu), 320, 224,
                  "pending VRAM updates survive recovery");

    for (const auto &quad : {
             gex::TexturedQuadDraw{
                 {-20, -4, -24, -8}, {50, 52, 56, 58}, {0, 8, 0, 8}, {0, 0, 1, 1}, 260, 0, 128, 128, 128, 0, false},
             gex::TexturedQuadDraw{
                 {10, 26, 6, 22}, {-12, -10, -6, -4}, {0, 8, 0, 8}, {0, 0, 1, 1}, 260, 0, 128, 128, 128, 0, false},
             gex::TexturedQuadDraw{
                 {10, 26, 6, 22}, {10, 10, 10, 10}, {0, 8, 0, 8}, {0, 0, 1, 1}, 260, 0, 128, 128, 128, 0, false},
         }) {
        renderer->begin_frame();
        renderer->draw_solid_rect({0, 0, 320, 224, 0, 0, 248, 0, false});
        renderer->draw_textured_quad(quad);
        renderer->draw_textured_quad(quad);
        renderer->draw_solid_rect({10, 10, 8, 8, 248, 0, 0, 0, false});
        ok &= renderer->present() != 0;
        std::vector<std::uint32_t> expected(320 * 224, 0xff0000ffu);
        for (int y = 10; y < 18; ++y)
            std::fill(expected.begin() + y * 320 + 10, expected.begin() + y * 320 + 18, 0xffff0000u);
        ok &= compare(*renderer, expected, 320, 224, "empty quad preserves subsequent draws");
    }
    for (const auto &viewport :
         {gex::RenderViewport{320, 224, 10, 10, false}, gex::RenderViewport{320, 0, 0, 320, false}}) {
        renderer->set_viewport(viewport);
        renderer->begin_frame();
        renderer->draw_solid_rect({0, 0, 320, 224, 248, 0, 0, 0, false});
        renderer->draw_solid_rect({10, 10, 8, 8, 0, 0, 248, 0, false});
        ok &= renderer->present() != 0;
        const int height = std::max(1, viewport.framebuffer_height);
        ok &= compare(*renderer, std::vector<std::uint32_t>(320 * height, 0xff000000u), 320, height,
                      "empty viewport clipping");
    }
    renderer->set_viewport({320, 224, 0, 320, false});

    std::vector<std::uint32_t> source(16 * 12);
    for (unsigned pattern = 0; pattern < 3; ++pattern) {
        std::uint32_t random = 0x1234abcd;
        for (unsigned i = 0; i < source.size(); ++i) {
            random = random * 1664525u + 1013904223u;
            if (pattern == 0)
                source[i] = 0xff000000u | ((i % 11) * 23 << 16) | ((i % 5) * 47 << 8) | ((i % 7) * 31);
            else if (pattern == 1)
                source[i] = i % 16 < i / 16 ? 0xffe7bd39u : 0xff29395au;
            else
                source[i] = 0xff606060u + (random & 0x000f0f0fu);
        }
        for (int upscale : {GEX_UPSCALE_NONE, GEX_UPSCALE_SCALE2X, GEX_UPSCALE_XBRZ})
            for (int deband : {0, 1}) {
                renderer->configure(GEX_SCALING_NEAREST, upscale, GEX_IMAGE_FIT_FIT, 0, deband);
                const int scale = upscale == GEX_UPSCALE_NONE ? 1 : 2;
#ifdef __EMSCRIPTEN__
                SDL_SetWindowSize(window, 16 * scale, 12 * scale);
                renderer->resize(16 * scale, 12 * scale);
#endif
                ok &= renderer->present_rgb({source.data(), 16 * 4, 16, 12, true});
                auto expected = source;
                if (deband)
                    gex::deband_frame(source.data(), 16, 12, expected.data(), false);
                if (scale == 2) {
                    std::vector<std::uint32_t> enlarged(source.size() * 4);
                    gex::upscale_2x(upscale, expected.data(), 16, 12, enlarged.data(), false, source.data());
                    expected.swap(enlarged);
                }
                ok &= compare(*renderer, expected, 16 * scale, 12 * scale, "RGB filters");
            }
    }

    renderer->configure(GEX_SCALING_NEAREST, GEX_UPSCALE_NONE, GEX_IMAGE_FIT_FIT, 0, 0);
    ok &= renderer->present_rgb({source.data(), 16 * 4, 16, 12, true});
    renderer->configure(GEX_SCALING_NEAREST, GEX_UPSCALE_XBRZ, GEX_IMAGE_FIT_FIT, 0, 1);
    ok &= renderer->repaint();
    auto filtered = source;
    gex::deband_frame(source.data(), 16, 12, filtered.data(), false);
    std::vector<std::uint32_t> enlarged(source.size() * 4);
    gex::upscale_2x(GEX_UPSCALE_XBRZ, filtered.data(), 16, 12, enlarged.data(), false, source.data());
    ok &= compare(*renderer, enlarged, 32, 24, "held-frame GPU filter changes");

    const std::uint32_t corners[]{0xff000000u, 0xff800000u, 0xff008000u, 0xff808000u};
    for (int scaling : {GEX_SCALING_NEAREST, GEX_SCALING_BILINEAR, GEX_SCALING_SHARP_BILINEAR}) {
        renderer->configure(scaling, GEX_UPSCALE_XBRZ, GEX_IMAGE_FIT_FIT, 0, 1);
        ok &= renderer->present_rgb({corners, 2 * 4, 2, 2, false});
        std::vector<std::uint32_t> presented;
        ok &= renderer->read_presented_pixels(presented, 4, 4);
        std::vector<std::uint32_t> expected(16);
        const unsigned linear[]{0, 32, 96, 128};
        const unsigned nearest[]{0, 0, 128, 128};
        const auto *ramp = scaling == GEX_SCALING_BILINEAR ? linear : nearest;
        for (unsigned y = 0; y < 4; ++y)
            for (unsigned x = 0; x < 4; ++x)
                expected[y * 4 + x] = 0xff000000u | (ramp[x] << 16) | (ramp[y] << 8);
        ok &= presented == expected;
        if (presented != expected)
            std::fprintf(stderr, "GPU presentation scaling %d failed\n", scaling);
    }

    renderer->configure(GEX_SCALING_NEAREST, GEX_UPSCALE_NONE, GEX_IMAGE_FIT_FIT, 0, 0);
    std::vector<std::uint32_t> black(320 * 240, 0xff000000u);
    gex_settings_mut()->performance_overlay = 1;
    gex::perf_overlay_reset();
    ok &= renderer->present_rgb({black.data(), 320 * 4, 320, 240, false});
    for (unsigned frames : {30u, 25u, 10u}) {
        gex::perf_overlay_sample_window(frames, 1000000, 0, false);
        auto expected = black;
        gex::perf_overlay_draw_rgb32(expected.data(), 320, 240, 320);
        std::vector<std::uint32_t> presented;
        ok &= renderer->read_presented_pixels(presented, 320, 240);
        ok &= presented == expected;
        if (presented != expected)
            std::fputs("GPU performance overlay failed\n", stderr);
    }
    renderer->suspend();
    ok &= renderer->resume();
    auto overlay_expected = black;
    gex::perf_overlay_draw_rgb32(overlay_expected.data(), 320, 240, 320);
    std::vector<std::uint32_t> overlay_restored;
    ok &= renderer->read_presented_pixels(overlay_restored, 320, 240);
    ok &= overlay_restored == overlay_expected;
#ifdef __EMSCRIPTEN__
    EM_ASM({
        const extension = Module.canvas.getContext("webgl2").getExtension("WEBGL_lose_context");
        extension.loseContext();
        setTimeout(extension.restoreContext.bind(extension), 50);
    });
    emscripten_sleep(250);
    ok &= renderer->repaint();
    gex::perf_overlay_sample_window(30, 1000000, 0, false);
    overlay_expected = black;
    gex::perf_overlay_draw_rgb32(overlay_expected.data(), 320, 240, 320);
    ok &= renderer->read_presented_pixels(overlay_restored, 320, 240);
    ok &= overlay_restored == overlay_expected;
#endif
    renderer->set_viewport({320, 224, 0, 320, false});
    renderer->begin_frame();
    renderer->draw_solid_rect({0, 0, 320, 224, 0, 0, 0, 0, false});
    ok &= renderer->present() != 0;
    gex::perf_overlay_sample_window(30, 1000000, 0, false);
    std::vector<std::uint16_t> overlay555(320 * 224);
    gex::perf_overlay_draw_rgb555(overlay555.data(), 320, 224, 320);
    overlay_expected.resize(320 * 224);
    for (unsigned i = 0; i < overlay555.size(); ++i)
        overlay_expected[i] = 0xff000000u | gex::frame_rgb(overlay555[i]);
    ok &= renderer->read_presented_pixels(overlay_restored, 320, 224);
    ok &= overlay_restored == overlay_expected;
    renderer->set_viewport({320, 224, 0, 320, true});
    ok &= renderer->present() != 0;
    gex::perf_overlay_sample_window(30, 1000000, 0, false);
    ok &= renderer->read_presented_pixels(overlay_restored, 320, 224);
    ok &= overlay_restored == overlay_expected;
    gex_settings_mut()->performance_overlay = 0;
    ok &= renderer->repaint();
    std::vector<std::uint32_t> overlay_disabled;
    ok &= renderer->read_presented_pixels(overlay_disabled, 320, 224);
    ok &= overlay_disabled == std::vector<std::uint32_t>(320 * 224, 0xff000000u);

    renderer.reset();
    SDL_DestroyWindow(window);
    SDL_Quit();
#ifdef GEX_TEST_DEFAULT_BGFX
    gex_settings_mut()->output_mode = GEX_OUTPUT_WINDOWED;
    gex_settings_mut()->windowed_scale = 1;
    gex_settings_mut()->renderer_api = static_cast<int>(requested_api);
    auto display = gex::VideoWindow::create();
    auto *bound = gex::active_renderer();
    if (!display || !bound)
        ok = false;
    else {
        bound->set_viewport({320, 224, 0, 320, false});
        bound->begin_frame();
        bound->draw_solid_rect({10, 10, 30, 20, 248, 0, 0, 0, false});
        ok &= bound->present() != 0;
#ifdef __ANDROID__
        auto *gpu = dynamic_cast<gex::BgfxRenderer *>(bound);
        std::vector<std::uint32_t> held;
        int held_width{}, held_height{};
        ok &= gpu && gpu->read_pixels(held, held_width, held_height);
        SDL_AddEventWatch(watch_lifecycle, nullptr);
        for (unsigned cycle = 1; cycle <= 2; ++cycle) {
            SDL_Log("bgfx Android lifecycle: READY %u", cycle);
            const auto deadline = SDL_GetTicks64() + 60000;
            while (returned_foreground < cycle && SDL_GetTicks64() < deadline) {
                if (!display->pump()) {
                    ok = false;
                    break;
                }
                SDL_Delay(10);
            }
            ok &= returned_foreground >= cycle;
            if (gpu)
                ok &= compare(*gpu, held, held_width, held_height, "Android native surface lifecycle");
        }
        SDL_DelEventWatch(watch_lifecycle, nullptr);
#endif
    }
    gex_settings_mut()->renderer_api = static_cast<int>(gex::GraphicsApi::software);
    gex_settings_apply_video();
    ok &= gex::active_renderer() == bound;
    display.reset();
    ok &= gex::active_renderer() == nullptr;
    display = gex::VideoWindow::create();
    ok &= display && gex::active_renderer() == nullptr;
    if (display)
        ok &= display->present({gex::framebuffer.data(), gex::vram_pitch, 320});
    display.reset();
#endif
    std::printf("bgfx synthetic parity: %s\n", ok ? "PASS" : "FAIL");
#ifdef __ANDROID__
    SDL_Log("bgfx synthetic parity: %s", ok ? "PASS" : "FAIL");
#endif
    return ok ? 0 : 1;
}
