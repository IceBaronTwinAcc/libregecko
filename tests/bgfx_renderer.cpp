#include "../src/platform/bgfx/renderer.h"
#include "gex/engine/render_api.h"
#include "gex/engine/perf_overlay.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/direct_draw.h"
#include "gex/engine/sprite_submit.h"
#include "gex/game/renderer_option.h"
#include "gex/engine/graphics_storage.h"
#include "gex/game/settings.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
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
extern short gGraphicsWindowTransparencyKeys[];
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

bool renderer_option_selection() {
    const auto active = gex::active_graphics_api();
    const auto saved = gex_settings_mut()->renderer_api;
    gex_settings_mut()->renderer_api =
        static_cast<int>(active == gex::GraphicsApi::software ? gex::GraphicsApi::vulkan : gex::GraphicsApi::software);
    gex::menu::RendererOption option;
    bool ok = option.value() == active;
    const int count = gex::graphics_api_count();
    int index = 0;
    for (int i = 0; i < count; ++i)
        if (gex::graphics_api_at(i) == active)
            index = i;
    for (int delta : {1, -1}) {
        for (int step = 1; step <= count; ++step) {
            const auto expected = gex::graphics_api_at((index + delta * step + count) % count);
            ok &= option.adjust(delta) == expected && option.value() == expected;
            ok &= gex::active_graphics_api() == active;
        }
    }
    gex_settings_mut()->renderer_api = saved;
    if (!ok)
        std::fputs("renderer option selection: FAIL\n", stderr);
    return ok;
}

bool partial_vram_recovery(gex::BgfxRenderer &renderer) {
    std::vector<std::uint16_t> texture(16 * 4, 0x83e0);
    bool ok = renderer.upload_vram({256, 0, 16, 4}, texture.data(), VramPixelEncoding::native);
    const auto present = [&] {
        renderer.begin_frame();
        renderer.draw_sprite({8, 8, 16, 4, 0, 0, 260, 0, 128, 128, 128, 0, false, true});
        return renderer.present() != 0;
    };
    const auto expected = [&] {
        std::vector<std::uint32_t> pixels(320 * 224, 0xff000000u);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 16; ++x)
                pixels[(y + 8) * 320 + x + 8] = 0xff000000u | gex::frame_rgb(texture[y * 16 + x]);
        return pixels;
    };
    ok &= present();
    const std::uint16_t red[]{0x801f, 0x801f, 0x801f, 0x801f, 0x801f, 0x801f};
    ok &= renderer.upload_vram({258, 0, 3, 2}, red, VramPixelEncoding::native);
    std::uint8_t blue[]{0, 0, 0xfc, 0, 0xfc, 0, 0xfc, 0, 0xfc};
    ok &= renderer.upload_vram({266, 2, 2, 2}, blue + 1, VramPixelEncoding::little_endian);
    std::fill(std::begin(blue), std::end(blue), 0);
    for (int y = 0; y < 2; ++y) {
        std::fill_n(texture.begin() + y * 16 + 2, 3, 0x801f);
        std::fill_n(texture.begin() + (y + 2) * 16 + 10, 2, 0xfc00);
    }
    ok &= present();
    ok &= compare(renderer, expected(), 320, 224, "disjoint partial VRAM uploads preserve untouched words");
    const std::uint16_t patch[]{0x801f, 0xfc00, 0x83e0, 0xffff, 0x801f, 0xfc00};
    ok &= renderer.upload_vram({261, 1, 3, 2}, patch, VramPixelEncoding::native);
    for (int y = 0; y < 2; ++y)
        std::copy_n(patch + y * 3, 3, texture.begin() + (y + 1) * 16 + 5);
    ok &= present();
    ok &= compare(renderer, expected(), 320, 224, "odd-width multirow VRAM upload pitch");
    ok &= present();
    const auto deadline = gex_milliseconds() + 40;
    ok &= renderer.set_half_step_deadline(deadline) && renderer.present_half_step() != 0;
    ok &= static_cast<std::int32_t>(gex_milliseconds() - deadline) >= 0;
    ok &= compare(renderer, expected(), 320, 224, "scheduled midpoint preserves pixels");
    const auto full_deadline = gex_milliseconds() + 40;
    ok &= renderer.set_full_step_deadline(full_deadline) && renderer.present() != 0;
    ok &= static_cast<std::int32_t>(gex_milliseconds() - full_deadline) >= 0;
    ok &= compare(renderer, expected(), 320, 224, "scheduled full step preserves pixels");
    const auto held = expected();
    renderer.capture_pause_backdrop();
    renderer.set_viewport({320, 224, 0, 320, true});
    const std::uint16_t pending = 0xffff;
    ok &= renderer.upload_vram({256, 0, 1, 1}, &pending, VramPixelEncoding::native);
    renderer.suspend();
    ok &= renderer.resume();
    ok &= compare(renderer, held, 320, 224, "cached recovery snapshot excludes pending uploads");
#ifdef __EMSCRIPTEN__
    EM_ASM({
        const extension = Module.canvas.getContext("webgl2").getExtension("WEBGL_lose_context");
        extension.loseContext();
        setTimeout(extension.restoreContext.bind(extension), 50);
    });
    emscripten_sleep(250);
    ok &= renderer.present() != 0;
    ok &= compare(renderer, held, 320, 224, "context recovery retains frozen and pending VRAM separately");
#endif
    renderer.release_pause_backdrop();
    renderer.set_viewport({320, 224, 0, 320, false});
    texture[0] = pending;
    ok &= present();
    ok &= compare(renderer, expected(), 320, 224, "pending partial upload after cached recovery");
    renderer.reset_vram();
    ok &= present();
    renderer.suspend();
    ok &= renderer.resume();
    ok &= compare(renderer, expected(), 320, 224, "VRAM cache reset retains latest recovery snapshot");
    return ok;
}

bool opaque_batch_order(gex::BgfxRenderer &renderer) {
    std::vector<std::uint16_t> texture(16 * 8);
    for (unsigned i = 0; i < texture.size(); ++i)
        texture[i] = static_cast<std::uint16_t>(0x8000u | (i % 31 + 1) | ((i % 23 + 1) << 5) | ((i % 17 + 1) << 10));
    bool ok = renderer.upload_vram({256, 0, 16, 8}, texture.data(), VramPixelEncoding::native);
    for (int y = 0; y < 8; ++y)
        std::copy_n(texture.begin() + y * 16, 16, gex::vram.begin() + y * gex::vram_pitch + 256);
    for (bool half_step : {false, true}) {
        renderer.begin_frame();
        std::fill(gex::framebuffer.begin(), gex::framebuffer.end(), 0);
        const auto sprite = [&](std::int16_t x, std::int16_t y, std::uint8_t u, std::uint8_t v, std::int16_t dx,
                                std::int16_t dy, bool semi, unsigned blend, std::uint8_t red) {
            const auto page = static_cast<std::uint16_t>(260 | (blend << 5));
            gex::DrawModeCommand mode{0, page, 0, gex::kOpcodeDrawMode, 0};
            inner_graphics_tiles(&mode);
            gex::SpriteCommand packet{0,
                                      red,
                                      128,
                                      128,
                                      static_cast<std::uint8_t>(gex::kOpcodeSprite | (semi ? 2 : 0)),
                                      static_cast<std::int16_t>(x + (half_step ? 0 : dx)),
                                      static_cast<std::int16_t>(y + (half_step ? 0 : dy)),
                                      static_cast<std::uint8_t>(u),
                                      static_cast<std::uint8_t>(v),
                                      0,
                                      8,
                                      4};
            inner_graphics_tiles(&packet);
            renderer.draw_sprite({x, y, 8, 4, u, v, page, 0, red, 128, 128, static_cast<std::uint8_t>(blend), semi,
                                  true, static_cast<std::int16_t>(dx), static_cast<std::int16_t>(dy)});
        };
        for (int i = 0; i < 2304; ++i) {
            const bool semi = i >= 1200 && i < 1204;
            sprite(i * 17 % 380 - 30, i * 11 % 250 - 10, i % 8, (i / 8) % 4, i % 7 - 3, i % 5 - 2, semi,
                   semi ? i % 4 : 0, i == 1800 ? 96 : 128);
            if (i == 1600) {
                gex::SolidRectCommand rect{0, 248, 0, 0, gex::kOpcodeSolidRect, 0, 0, 64, 64};
                inner_graphics_tiles(&rect);
                renderer.draw_solid_rect({0, 0, 64, 64, 248, 0, 0, 0, false});
                renderer.draw_textured_quad(
                    {{0, 8, 0, 8}, {0, 0, 0, 0}, {0, 8, 0, 8}, {0, 0, 0, 0}, 260, 0, 128, 128, 128, 0, false});
            }
        }
        sprite(-16, 8, 0, 0, 24, 0, false, 0, 128);
        sprite(320, 16, 0, 0, -24, 0, false, 0, 128);
        sprite(319, 223, 0, 0, 0, 0, true, 0, 128);
        ok &= (half_step ? renderer.present_half_step() : renderer.present()) != 0;
        ok &= compare(renderer, software_pixels(), 320, 224, "opaque batches preserve order, clipping and offsets");
    }
    return ok;
}

bool blend_snapshot_dependencies(gex::BgfxRenderer &renderer) {
    std::vector<std::uint16_t> texture(16 * 8, 0x9d73);
    bool ok = renderer.upload_vram({256, 0, 16, 8}, texture.data(), VramPixelEncoding::native);
    for (int y = 0; y < 8; ++y)
        std::copy_n(texture.begin() + y * 16, 16, gex::vram.begin() + y * gex::vram_pitch + 256);
    for (unsigned blend = 0; blend < 4; ++blend)
        for (bool half_step : {false, true}) {
            renderer.begin_frame();
            std::fill(gex::framebuffer.begin(), gex::framebuffer.end(), 0);
            const auto page = static_cast<std::uint16_t>(260 | (blend << 5));
            gex::DrawModeCommand mode{0, page, 0, gex::kOpcodeDrawMode, 0};
            inner_graphics_tiles(&mode);
            const auto sprite = [&](std::int16_t x, std::int16_t y, bool semi, std::int16_t dx = 0) {
                gex::SpriteCommand packet{0,
                                          128,
                                          128,
                                          128,
                                          static_cast<std::uint8_t>(gex::kOpcodeSprite | (semi ? 2 : 0)),
                                          static_cast<std::int16_t>(x + (half_step ? 0 : dx)),
                                          y,
                                          0,
                                          0,
                                          0,
                                          8,
                                          4};
                inner_graphics_tiles(&packet);
                renderer.draw_sprite(
                    {x, y, 8, 4, 0, 0, page, 0, 128, 128, 128, static_cast<std::uint8_t>(blend), semi, true, dx, 0});
            };
            const auto rect = [&](std::int16_t x, std::int16_t y, unsigned opacity) {
                gex::AlphaRectCommand packet{{0, 40, 248, 152, gex::kOpcodeAlphaRect, x, y, 8, 4}, opacity};
                inner_graphics_tiles(&packet);
                renderer.draw_solid_rect({x, y, 8, 4, 40, 248, 152, 0, false, static_cast<std::uint8_t>(opacity)});
            };
            sprite(8, 8, true);
            sprite(80, 8, true);
            rect(152, 8, 129);
            sprite(8, 8, true);
            sprite(216, 8, false);
            sprite(232, 8, false);
            sprite(232, 8, true);
            rect(152, 8, 129);
            sprite(-8, 16, true, 12);
            sprite(4, 16, true);
            sprite(320, 24, true, -12);
            sprite(308, 24, true);
            gex::TexturedQuadCommand quad{};
            quad.red = quad.green = quad.blue = 128;
            quad.opcode = gex::kOpcodeTexturedQuad | 2;
            quad.x0 = quad.x2 = 24;
            quad.x1 = quad.x3 = 32;
            quad.y0 = quad.y1 = 40;
            quad.y2 = quad.y3 = 44;
            quad.u1 = quad.u3 = 8;
            quad.v2 = quad.v3 = 4;
            quad.tpage = page;
            inner_graphics_tiles(&quad);
            renderer.draw_textured_quad({{24, 32, 24, 32},
                                         {40, 40, 44, 44},
                                         {0, 8, 0, 8},
                                         {0, 0, 4, 4},
                                         page,
                                         0,
                                         128,
                                         128,
                                         128,
                                         static_cast<std::uint8_t>(blend),
                                         true});
            rect(32, 40, 129);
            sprite(280, 100, true);
            for (unsigned i = 0; i < 260; ++i)
                sprite(0, 200, false);
            sprite(0, 200, true);
            ok &= (half_step ? renderer.present_half_step() : renderer.present()) != 0;
            ok &= compare(renderer, software_pixels(), 320, 224,
                          "blend snapshot dependencies, opaque batches, edge coverage and bounded fallback");
        }
    return ok;
}

bool cached_performance_location(gex::BgfxRenderer &renderer) {
    const auto saved_player = gPlayerObject;
    const auto saved_level = gBlockAnims;
    const int saved_loaded = gLevelLoadedLevelIndex, saved_current = gCurrentLevelIndex;
    const int saved_drawing = gLevelTileDrawingEnabled;
    GXObject player{};
    unsigned char map{};
    gex::LevelState level{};
    level.map = &map;
    gPlayerObject = &player;
    gBlockAnims = &level;
    gLevelLoadedLevelIndex = gCurrentLevelIndex = 2;
    gLevelTileDrawingEnabled = 1;
    gex_settings_mut()->performance_overlay = 1;
    const std::vector<std::uint32_t> black(320 * 240, 0xff000000u);
    bool ok = renderer.present_rgb({black.data(), 320 * 4, 320, 240, false});
    for (int x : {10, 10, 20, 1000, 1000}) {
        player.gob_xpos = x * 65536;
        gex::perf_overlay_sample_window(30, 1000000, 0, false);
        auto expected = black;
        gex::perf_overlay_draw_rgb32(expected.data(), 320, 240, 320);
        std::vector<std::uint32_t> actual;
        ok &= renderer.read_presented_pixels(actual, 320, 240) && actual == expected;
    }
    gLevelTileDrawingEnabled = 0;
    auto expected = black;
    gex::perf_overlay_draw_rgb32(expected.data(), 320, 240, 320);
    std::vector<std::uint32_t> actual;
    ok &= renderer.read_presented_pixels(actual, 320, 240) && actual == expected;
    gPlayerObject = saved_player;
    gBlockAnims = saved_level;
    gLevelLoadedLevelIndex = saved_loaded;
    gCurrentLevelIndex = saved_current;
    gLevelTileDrawingEnabled = saved_drawing;
    gex_settings_mut()->performance_overlay = 0;
    if (!ok)
        std::fputs("cached performance location text: FAIL\n", stderr);
    return ok;
}

bool cached_touch_overlay(gex::BgfxRenderer &renderer) {
    bool ok = true, visible = true;
    std::uint64_t revision = 1;
    std::uint32_t color = 0xff123456u;
    std::vector<std::uint32_t> pixels;
    const auto painter = [&](int width, int height) -> gex::BgfxRenderer::OverlayFrame {
        pixels.assign(width * height, color);
        return visible ? gex::BgfxRenderer::OverlayFrame{pixels.data(), revision} : gex::BgfxRenderer::OverlayFrame{};
    };
    renderer.set_overlay_painter(painter);
    const std::uint32_t black = 0xff000000u;
    renderer.configure(GEX_SCALING_NEAREST, GEX_UPSCALE_NONE, GEX_IMAGE_FIT_FIT, 0, 0);
    ok &= renderer.present_rgb({&black, 4, 1, 1, false});
    const auto check = [&](std::uint32_t expected, int width = 32, int height = 24) {
        std::vector<std::uint32_t> presented;
        return renderer.read_presented_pixels(presented, width, height) &&
               presented == std::vector<std::uint32_t>(width * height, expected);
    };
    ok &= check(color);
    color = 0xff654321u;
    ok &= check(0xff123456u);
    ++revision;
    ok &= check(color);
    visible = false;
    ok &= check(black);
    visible = true;
    ok &= check(color);
    ok &= check(color, 64, 32);
    color = 0xffabcdefu;
    renderer.set_overlay_painter(painter);
    ok &= check(color);
    renderer.suspend();
    ok &= renderer.resume() && check(color);
    revision = 0;
    color = 0xff13579bu;
    ok &= check(color);
    color = 0xff2468acu;
    ok &= check(color);

    int patch_width = 32, patch_height = 24;
    std::uint64_t previous_revision = 0;
    revision = 100;
    std::vector<gex::BgfxRenderer::OverlayFrame::Region> dirty;
    pixels.assign(patch_width * patch_height, 0xff123456u);
    auto expected = pixels;
    renderer.set_overlay_painter([&](int width, int height) -> gex::BgfxRenderer::OverlayFrame {
        if (!visible || width != patch_width || height != patch_height)
            return {};
        return {pixels.data(), revision, previous_revision, dirty};
    });
    const auto check_patch = [&](const char *name) {
        std::vector<std::uint32_t> presented;
        const bool matches =
            renderer.read_presented_pixels(presented, patch_width, patch_height) && presented == expected;
        if (!matches)
            std::fprintf(stderr, "Touch overlay partial upload failed: %s\n", name);
        return matches;
    };
    ok &= check_patch("initial full upload");
    previous_revision = revision++;
    dirty = {{2, 3, 7, 5}, {20, 16, 5, 4}};
    for (const auto &rect : dirty)
        for (int y = rect.y; y < rect.y + rect.height; ++y)
            for (int x = rect.x; x < rect.x + rect.width; ++x)
                expected[y * patch_width + x] = pixels[y * patch_width + x] = 0xff336699u + x * 37 + y * 113;
    pixels[0] = 0xffabcdefu;
    ok &= check_patch("multiple regions preserve pixels outside damage");
    pixels[1] = 0xff987654u;
    ok &= check_patch("unchanged revision does not upload");
    ++revision;
    previous_revision = revision++;
    expected = pixels;
    ok &= check_patch("missed CPU revision forces full upload");
    visible = false;
    expected.assign(pixels.size(), black);
    ok &= check_patch("hidden");
    ++revision;
    previous_revision = revision++;
    pixels[2] = 0xff2468acu;
    visible = true;
    expected = pixels;
    ok &= check_patch("missed hidden updates");
    patch_width = 64;
    patch_height = 32;
    pixels.assign(patch_width * patch_height, 0xff13579bu);
    expected = pixels;
    previous_revision = revision++;
    ok &= check_patch("resize forces full upload");
    pixels[3] = 0xff123456u;
    expected = pixels;
    renderer.suspend();
    ok &= renderer.resume() && check_patch("recovery forces full upload");
    previous_revision = revision++;
    dirty = {{-1, 0, 4, 4}};
    pixels[4] = 0xff654321u;
    expected = pixels;
    ok &= check_patch("invalid damage falls back to full upload");

    renderer.set_overlay_painter({});
    ok &= check(black);
    if (!ok)
        std::fputs("Cached touch overlay upload, visibility, resize or recovery failed\n", stderr);
    return ok;
}

bool cross_material_batches(gex::BgfxRenderer &renderer) {
    bool ok = true;
    const auto upload = [&](Rect16 rect, const std::vector<std::uint16_t> &pixels) {
        ok &= renderer.upload_vram(rect, pixels.data(), VramPixelEncoding::native);
        for (int y = 0; y < rect.h; ++y)
            std::copy_n(pixels.begin() + y * rect.w, rect.w,
                        gex::vram.begin() + (rect.y + y) * gex::vram_pitch + rect.x);
    };
    std::vector<std::uint16_t> palette(16);
    for (unsigned i = 1; i < palette.size(); ++i)
        palette[i] = static_cast<std::uint16_t>((i & 1 ? 0x8000 : 0) | i | ((31 - i) << 5) | ((i * 2) << 10));
    upload({0, 480, 16, 1}, palette);
    std::reverse(palette.begin(), palette.end());
    upload({1008, 511, 16, 1}, palette);
    for (int y : {0, 256})
        for (unsigned depth = 0; depth < 3; ++depth) {
            const int divisor = depth == 0 ? 4 : (depth == 1 ? 2 : 1);
            const int width = 16 / divisor;
            std::vector<std::uint16_t> texture(width * 8);
            for (int row = 0; row < 8; ++row)
                for (int x = 0; x < 16; ++x) {
                    const unsigned index = (x + row * 3) % 16;
                    if (depth == 2)
                        texture[row * width + x] = palette[index];
                    else
                        texture[row * width + x / divisor] |= index << ((x % divisor) * (depth == 0 ? 4 : 8));
                }
            upload({static_cast<std::int16_t>(256 + depth * 64), static_cast<std::int16_t>(y),
                    static_cast<std::int16_t>(width), 8},
                   texture);
        }
    for (bool half_step : {false, true}) {
        renderer.begin_frame();
        std::fill(gex::framebuffer.begin(), gex::framebuffer.end(), 0);
        for (int i = 0; i < 2304; ++i) {
            const auto x = static_cast<std::int16_t>(i * 17 % 380 - 30);
            const auto y = static_cast<std::int16_t>(i * 11 % 250 - 10);
            const bool solid = i % 17 == 0;
            const bool continuous = !solid && i % 7 == 0;
            const auto dx = static_cast<std::int16_t>(solid ? 0 : i % 7 - 3);
            const auto dy = static_cast<std::int16_t>(solid ? 0 : i % 5 - 2);
            const auto red = static_cast<std::uint8_t>(continuous ? 128 : i * 19 % 255);
            const auto green = static_cast<std::uint8_t>(continuous ? 128 : i * 37 % 255);
            const auto blue = static_cast<std::uint8_t>(continuous ? 128 : i * 53 % 255);
            const auto px = static_cast<std::int16_t>(x + (half_step ? 0 : dx));
            const auto py = static_cast<std::int16_t>(y + (half_step ? 0 : dy));
            const bool semi = i >= 1100 && i < 1104;
            if (solid) {
                gex::SolidRectCommand rect{
                    0,  red, green, blue, static_cast<std::uint8_t>(gex::kOpcodeSolidRect | (semi ? 2 : 0)),
                    px, py,  8,     4};
                inner_graphics_tiles(&rect);
                renderer.draw_solid_rect({x, y, 8, 4, red, green, blue, 0, semi});
                continue;
            }
            const auto page = static_cast<std::uint16_t>((4 + i % 3) | ((i / 6 % 2) << 4) | ((i % 3) << 7));
            const auto clut = static_cast<std::uint16_t>(i & 1 ? 32767 : 480 * 64);
            const auto u = static_cast<std::uint8_t>(i % 8);
            const auto v = static_cast<std::uint8_t>(i / 8 % 4);
            gex::DrawModeCommand mode{0, page, 0, gex::kOpcodeDrawMode, 0};
            inner_graphics_tiles(&mode);
            gex::SpriteCommand sprite{
                0, red,  green, blue, static_cast<std::uint8_t>(gex::kOpcodeSprite | (semi ? 2 : 0)), px, py, u,
                v, clut, 8,     4};
            inner_graphics_tiles(&sprite);
            if (continuous)
                renderer.draw_textured_quad(
                    {{x, static_cast<std::int16_t>(x + 8), x, static_cast<std::int16_t>(x + 8)},
                     {y, y, static_cast<std::int16_t>(y + 4), static_cast<std::int16_t>(y + 4)},
                     {u, static_cast<std::uint16_t>(u + 8), u, static_cast<std::uint16_t>(u + 8)},
                     {v, v, static_cast<std::uint16_t>(v + 4), static_cast<std::uint16_t>(v + 4)},
                     page,
                     clut,
                     red,
                     green,
                     blue,
                     0,
                     semi,
                     dx,
                     dy,
                     255,
                     true});
            else
                renderer.draw_sprite({x, y, 8, 4, u, v, page, clut, red, green, blue, 0, semi, true, dx, dy});
        }
        ok &= (half_step ? renderer.present_half_step() : renderer.present()) != 0;
        ok &= compare(renderer, software_pixels(), 320, 224,
                      "cross-material batches preserve palettes, depths, colors, UV bounds and midpoint offsets");
    }
    return ok;
}
} // namespace

int main(int argc, char **argv) {
    SDL_SetMainReady();
    const auto requested_api =
        argc > 1 ? static_cast<gex::GraphicsApi>(std::atoi(argv[1])) : gex::GraphicsApi::automatic;
#ifdef __ANDROID__
    if (argc > 2 && std::strcmp(argv[2], "--android-session") == 0) {
        SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
        gex_settings_init();
        gex_settings_mut()->renderer_api = static_cast<int>(requested_api);
        bool ok = gGameMainLoopState == 0;
        auto display = gex::VideoWindow::create();
        ok &= display && gex::active_graphics_api() == requested_api;
        if (display) {
            ok &= display->present({gex::framebuffer.data(), gex::vram_pitch, 320});
            SDL_AddEventWatch(watch_lifecycle, nullptr);
            SDL_Log("bgfx Android session: READY api=%d", static_cast<int>(requested_api));
            const auto deadline = SDL_GetTicks64() + 30000;
            while (returned_foreground == 0 && SDL_GetTicks64() < deadline) {
                if (!display->pump()) {
                    ok = false;
                    break;
                }
                SDL_Delay(10);
            }
            ok &= returned_foreground == 1;
            ok &= display->pump() && display->present({gex::framebuffer.data(), gex::vram_pitch, 320});
            ok &= gex::active_graphics_api() == requested_api;
            SDL_DelEventWatch(watch_lifecycle, nullptr);
        }
        display.reset();
        gGameMainLoopState = 2;
        SDL_Log("bgfx Android session: %s api=%d", ok ? "PASS" : "FAIL", static_cast<int>(requested_api));
        return ok ? 0 : 1;
    }
#endif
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
        ok &= renderer_option_selection();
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
    renderer->set_viewport({320, 224, 0, 320, true});
    const auto failed_deadline = gex_milliseconds() + 40;
    bool ok = renderer->set_full_step_deadline(failed_deadline);
    ok &= renderer->present() == 0;
    ok &= static_cast<std::int32_t>(gex_milliseconds() - failed_deadline) >= 0;
    const auto cancelled_deadline = gex_milliseconds() + 2000;
    ok &= renderer->set_full_step_deadline(cancelled_deadline);
    ok &= renderer->set_half_step_deadline(cancelled_deadline);
    ok &= !renderer->repaint() && renderer->present_half_step() == 0 && renderer->present() == 0;
    ok &= static_cast<std::int32_t>(gex_milliseconds() - cancelled_deadline) < 0;
    renderer->set_viewport({320, 224, 0, 320, false});
    ok &= graphics_init_vram_and_modulation_table() != 0;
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
    backdrop[239 * 320] = 0x00ff0000;
    ok &= compare(*renderer, backdrop, 320, 240, "standalone loading card");
    renderer->suspend();
    ok &= renderer->resume();
    ok &= compare(*renderer, backdrop, 320, 240, "loading card recovery");

    const std::vector<short> saved_loading(gGraphicsWindowTransparencyKeys, gGraphicsWindowTransparencyKeys + 160 * 21);
    const short loading_colors[]{0x7c1f, 0x001f, 0x03e0, 0x7c00, 0, 0x7fff};
    for (int i = 0; i < 160 * 21; ++i)
        gGraphicsWindowTransparencyKeys[i] = loading_colors[i % 6];
    gex::bind_renderer(nullptr);
    graphics_draw_keyed_window_backdrop();
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 320; ++x)
            backdrop[y * 320 + x] = gex::frame_rgb(gex::framebuffer[y * gex::vram_pitch + x]);
    gex::bind_renderer(renderer.get());
    graphics_draw_keyed_window_backdrop();
    gex::bind_renderer(nullptr);
    std::copy(saved_loading.begin(), saved_loading.end(), gGraphicsWindowTransparencyKeys);
    ok &= compare(*renderer, backdrop, 320, 240, "keyed loading bitmap software color parity");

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

    std::vector<std::uint16_t> atlas(16 * 16, 0xfc1fu);
    for (unsigned y = 0; y < 8; ++y)
        for (unsigned x = 0; x < 8; ++x)
            atlas[(y + 4) * 16 + x + 4] =
                static_cast<std::uint16_t>(0x8000u | (x + 1) | ((y + 1) << 5) | ((x + y + 1) << 10));
    ok &= renderer->upload_vram({256, 0, 16, 16}, atlas.data(), VramPixelEncoding::native);
    ImageCacheEntry cache{};
    cache.id = 4 | (2 << 7) | (4 << 16) | (4 << 24);
    for (unsigned flip = 0; flip < 4; ++flip) {
        if (!flip) {
            renderer->begin_frame();
            renderer->draw_sprite({40, 32, 8, 8, 4, 4, 4 | (2 << 7), 0, 128, 128, 128, 0, false, true});
        } else {
            char image[36]{};
            image[16] = 0x42;
            image[20] = 1;
            image[22] = image[23] = 8;
            auto *saved_cache = gGobTextureCacheEntries;
            gGobTextureCacheEntries = &cache;
            gex::bind_renderer(renderer.get());
            graphics_operation_primary(image, flip & 1 ? 48 : 40, flip & 2 ? 40 : 32, nullptr, 0x7f7f7f,
                                       (flip & 1 ? 0x80000000u : 0) | (flip & 2 ? 0x40000000u : 0), 0, 0,
                                       VramPixelEncoding::native);
            gGobTextureCacheEntries = saved_cache;
        }
        ok &= renderer->present() != 0;
        gex::bind_renderer(nullptr);
        std::vector<std::uint32_t> expected(320 * 224, 0xff000000u);
        for (unsigned y = 0; y < 8; ++y)
            for (unsigned x = 0; x < 8; ++x)
                expected[(y + 32) * 320 + x + 40] =
                    0xff000000u | gex::frame_rgb(atlas[(4 + (flip & 2 ? 7 - y : y)) * 16 + 4 + (flip & 1 ? 7 - x : x)]);
        ok &= compare(*renderer, expected, 320, 224, "plain and primary flipped sprite alignment");
    }
    for (const auto &size : {std::pair<int, int>{8, 8}, {13, 17}, {5, 3}})
        for (unsigned flip = 0; flip < 4; ++flip) {
            gex::TexturedQuadCommand quad{};
            quad.x0 = quad.x2 = 40 + (flip & 1 ? size.first : 0);
            quad.x1 = quad.x3 = 40 + (flip & 1 ? 0 : size.first);
            quad.y0 = quad.y1 = 32 + (flip & 2 ? size.second : 0);
            quad.y2 = quad.y3 = 32 + (flip & 2 ? 0 : size.second);
            gex::DirectTextureCursor cursor;
            cursor.tile = &cache;
            cursor.write_quad_texture(&quad, 8, 8, 0x808080);
            gex::bind_renderer(renderer.get());
            gex::draw_quad_payload(&quad, 0x808080, 0, 0, &cursor);
            ok &= renderer->present() != 0;
            gex::bind_renderer(nullptr);
            std::vector<std::uint32_t> expected(320 * 224, 0xff000000u);
            for (int y = 0; y < size.second; ++y)
                for (int x = 0; x < size.first; ++x) {
                    const int tx = ((2 * (flip & 1 ? size.first - 1 - x : x) + 1) * 8) / (2 * size.first);
                    const int ty = ((2 * (flip & 2 ? size.second - 1 - y : y) + 1) * 8) / (2 * size.second);
                    const int source_x = 4 + tx;
                    const int source_y = 4 + ty;
                    expected[(y + 32) * 320 + x + 40] = 0xff000000u | gex::frame_rgb(atlas[source_y * 16 + source_x]);
                }
            ok &= compare(*renderer, expected, 320, 224, "direct sprite texel centers and atlas edges");
        }
    {
        gex::TexturedQuadCommand quad{};
        quad.x0 = 72;
        quad.y0 = 32;
        quad.x1 = 85;
        quad.y1 = 36;
        quad.x2 = 74;
        quad.y2 = 43;
        quad.x3 = 87;
        quad.y3 = 47;
        gex::DirectTextureCursor cursor;
        cursor.tile = &cache;
        cursor.write_quad_texture(&quad, 8, 8, 0x808080);
        gex::bind_renderer(renderer.get());
        gex::draw_quad_payload(&quad, 0x808080, 0, 0, &cursor);
        ok &= renderer->present() != 0;
        gex::bind_renderer(nullptr);
        std::vector<std::uint32_t> expected(320 * 224, 0xff000000u);
        for (int y = 32; y < 47; ++y)
            for (int x = 72; x < 87; ++x) {
                const double dx = x + 0.5 - 72, dy = y + 0.5 - 32;
                const double u = (11 * dx - 2 * dy) / 135, v = (-4 * dx + 13 * dy) / 135;
                if (u >= 0 && u < 1 && v >= 0 && v < 1)
                    expected[y * 320 + x] =
                        0xff000000u |
                        gex::frame_rgb(atlas[(4 + static_cast<int>(v * 8)) * 16 + 4 + static_cast<int>(u * 8)]);
            }
        ok &= compare(*renderer, expected, 320, 224, "direct transformed sprite texel centers");
    }

    ok &= partial_vram_recovery(*renderer);
    ok &= opaque_batch_order(*renderer);
    ok &= blend_snapshot_dependencies(*renderer);
    ok &= cross_material_batches(*renderer);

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
    for (unsigned frames : {30u, 30u, 25u, 10u, 30u}) {
        gex::perf_overlay_sample_window(frames, 1000000, 0, false);
        auto expected = black;
        gex::perf_overlay_draw_rgb32(expected.data(), 320, 240, 320);
        std::vector<std::uint32_t> presented;
        ok &= renderer->read_presented_pixels(presented, 320, 240);
        ok &= presented == expected;
        if (presented != expected)
            std::fputs("GPU performance overlay failed\n", stderr);
    }
    for (bool fps60 : {false, true, false}) {
        gex::perf_overlay_sample_window(30, 1000000, 0, fps60);
        auto expected = black;
        gex::perf_overlay_draw_rgb32(expected.data(), 320, 240, 320);
        std::vector<std::uint32_t> presented;
        ok &= renderer->read_presented_pixels(presented, 320, 240) && presented == expected;
        std::vector<std::uint32_t> enlarged(640 * 480);
        for (int y = 0; y < 480; ++y)
            for (int x = 0; x < 640; ++x)
                enlarged[y * 640 + x] = expected[(y / 2) * 320 + x / 2];
        ok &= renderer->read_presented_pixels(presented, 640, 480) && presented == enlarged;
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

    ok &= cached_performance_location(*renderer);
    ok &= cached_touch_overlay(*renderer);
    renderer.reset();
    SDL_DestroyWindow(window);
    SDL_Quit();
#ifdef GEX_TEST_DEFAULT_BGFX
    gex_settings_mut()->output_mode = GEX_OUTPUT_WINDOWED;
    gex_settings_mut()->windowed_scale = 1;
    gex_settings_mut()->renderer_api = static_cast<int>(requested_api);
    auto display = gex::VideoWindow::create();
    ok &= renderer_option_selection();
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
    ok &= renderer_option_selection();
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
