#include "gex/game/settings.h"
#include "gex/platform/video.h"
#include "gex/engine/render_api.h"
#include "../src/platform/sdl2/circle_geometry.h"
#include "../src/platform/sdl2/touch_overlay.h"

#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

extern "C" int gex_platform_touch_layout_write(const void *, std::size_t);

namespace {
std::vector<std::uint32_t> capture(SDL_Renderer *renderer) {
    int width = 0, height = 0;
    if (SDL_GetRendererOutputSize(renderer, &width, &height) != 0)
        return {};
    std::vector<std::uint32_t> result(width * height);
    if (SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, result.data(), width * 4) != 0)
        return {};
    return result;
}

bool touch_cache(SDL_Renderer *renderer) {
    gex::sdl::TouchOverlay touch;
    touch.open_editor();
    int width = 0, height = 0;
    SDL_GetRendererOutputSize(renderer, &width, &height);
    std::uint64_t revision = 0;
    unsigned paints = 0;
    std::vector<std::uint32_t> cached;
    const auto paint = [&] {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
        SDL_RenderClear(renderer);
        touch.render(renderer, width, height);
        SDL_RenderPresent(renderer);
        return capture(renderer);
    };
    const auto check = [&] {
        const auto next = touch.render_revision();
        if (next != revision) {
            cached = paint();
            revision = next;
            ++paints;
        }
        return !cached.empty() && cached == paint();
    };
    bool ok = check();
    for (int i = 0; i < 10; ++i)
        ok &= check();
    ok &= paints == 1;
    SDL_Event event{};
    event.type = SDL_MOUSEWHEEL;
    event.wheel.y = 1;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    event.wheel.y = -1;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    touch.set_safe_area(20, 12, 8, 4);
    ok &= check();
    touch.close_editor(false);
    ok &= check();
    event = {};
    event.type = SDL_FINGERDOWN;
    event.tfinger.fingerId = 1;
    event.tfinger.x = 0.84f;
    event.tfinger.y = 0.80f;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    touch.apply_settings(0, 25, 100, 0);
    ok &= check();
    event.type = SDL_FINGERMOTION;
    event.tfinger.x = 0.13f;
    event.tfinger.y = 0.72f;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    event.type = SDL_FINGERUP;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    event.type = SDL_FINGERDOWN;
    event.tfinger.fingerId = 2;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    event.type = SDL_FINGERMOTION;
    event.tfinger.x = 0.20f;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    event.type = SDL_FINGERUP;
    touch.handle_event(event, width, height, width, height);
    ok &= check();
    touch.release_all_inputs();
    touch.notify_non_touch_input();
    ok &= check();
    touch.release_textures();
    return ok;
}

bool touch_damage_cache(const char *layout = "v1\n", bool stick = false) {
    if (!gex_platform_touch_layout_write(layout, SDL_strlen(layout)))
        return false;
    gex::sdl::TouchOverlay touch;
    gex::sdl::TouchOverlayRaster cache(touch);
    std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> reference_surface(nullptr, SDL_FreeSurface);
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> reference(nullptr, SDL_DestroyRenderer);
    int width = 961, height = 541;
    bool ok = true;
    const auto check = [&](const char *name, bool partial = false) {
        const auto &frame = cache.paint(width, height);
        if (!frame.pixels) {
            std::fprintf(stderr, "Touch damage cache missing raster: %s\n", name);
            return false;
        }
        if (!reference_surface || reference_surface->w != width || reference_surface->h != height) {
            touch.release_textures();
            reference.reset();
            reference_surface.reset(SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888));
            reference.reset(reference_surface ? SDL_CreateSoftwareRenderer(reference_surface.get()) : nullptr);
        }
        if (!reference)
            return false;
        SDL_SetRenderDrawColor(reference.get(), 0, 0, 0, 0);
        SDL_RenderClear(reference.get());
        touch.render(reference.get(), width, height);
        SDL_RenderPresent(reference.get());
        const auto expected = capture(reference.get());
        bool matches = !expected.empty() && std::equal(expected.begin(), expected.end(), frame.pixels);
        if (partial) {
            std::size_t dirty_pixels = 0;
            for (const auto &rect : frame.dirty)
                dirty_pixels += rect.w * rect.h;
            matches &= frame.previous_revision != 0 && dirty_pixels > 0 && dirty_pixels < expected.size() / 2;
        }
        if (!matches)
            std::fprintf(stderr, "Touch damage cache pixel/damage mismatch: %s\n", name);
        return matches;
    };
    const auto finger = [&](Uint32 type, SDL_FingerID id, float x, float y) {
        SDL_Event event{};
        event.type = type;
        event.tfinger.fingerId = id;
        event.tfinger.x = x;
        event.tfinger.y = y;
        touch.handle_event(event, width, height, width, height);
    };
    touch.init();
    touch.apply_settings(0, 70, 100, 0);
    finger(SDL_FINGERDOWN, 1, 0.84f, 0.80f);
    ok &= check("initial allocation");
    const auto initial_revision = cache.paint(width, height).revision;
    ok &= cache.paint(width, height).dirty.empty();
    finger(SDL_FINGERUP, 1, 0.84f, 0.80f);
    ok &= check("release", true);
    ok &= cache.paint(width, height).revision != initial_revision;
    finger(SDL_FINGERDOWN, 1, 0.84f, 0.80f);
    finger(SDL_FINGERDOWN, 2, 0.74f, 0.65f);
    ok &= check("simultaneous buttons", true);
    finger(SDL_FINGERDOWN, 3, 0.16f, 0.721f);
    ok &= check("direction press", true);
    const auto right_revision = cache.paint(width, height).revision;
    finger(SDL_FINGERMOTION, 3, 0.16f, 0.719f);
    ok &= check("same D-pad direction");
    ok &= (cache.paint(width, height).revision != right_revision) == stick;
    ok &= cache.paint(width, height).dirty.empty();
    finger(SDL_FINGERMOTION, 3, 0.10f, 0.65f);
    ok &= check("direction change", true);
    if (!stick)
        for (const auto &offset : std::vector<SDL_FPoint>{{-0.07f, 0},
                                                          {0, 0.12f},
                                                          {0, -0.12f},
                                                          {0.07f, 0},
                                                          {-0.07f, -0.12f},
                                                          {0.07f, -0.12f},
                                                          {-0.07f, 0.12f},
                                                          {0.07f, 0.12f},
                                                          {0, 0}}) {
            finger(SDL_FINGERUP, 3, 0.13f, 0.72f);
            ok &= check("release before unseen direction", true);
            finger(SDL_FINGERDOWN, 3, 0.13f + offset.x, 0.72f + offset.y);
            ok &= check("previously unseen D-pad direction", true);
        }
    if (stick)
        for (int i = 0; i < 40; ++i) {
            finger(SDL_FINGERMOTION, 3, 0.13f + 0.07f * std::cos(i * 0.11f), 0.72f + 0.12f * std::sin(i * 0.11f));
            ok &= check("stick state cache eviction", true);
        }
    touch.release_all_inputs();
    ok &= check("release all", true);
    if (SDL_strstr(layout, "9 dpad")) {
        finger(SDL_FINGERDOWN, 9, 0.99f, 0.99f);
        ok &= check("screen-edge control", true);
        touch.release_all_inputs();
        ok &= check("screen-edge release", true);
    }
    touch.apply_settings(0, 25, 100, 0);
    ok &= check("opacity");
    finger(SDL_FINGERDOWN, 3, 0.16f, 0.72f);
    ok &= check("first D-pad press after opacity change", true);
    touch.release_all_inputs();
    ok &= check("D-pad release after opacity change", true);
    touch.set_safe_area(20, 12, 8, 4);
    ok &= check("safe area");
    touch.open_editor();
    ok &= check("editor");
    SDL_Event event{};
    event.type = SDL_MOUSEWHEEL;
    event.wheel.y = 1;
    touch.handle_event(event, width, height, width, height);
    ok &= check("editor scale");
    finger(SDL_FINGERDOWN, 8, 0.13f, 0.72f);
    finger(SDL_FINGERMOTION, 8, 0.20f, 0.60f);
    ok &= check("editor layout drag");
    touch.close_editor(false);
    ok &= check("editor close");
    touch.notify_non_touch_input();
    ok &= !cache.paint(width, height).pixels;
    finger(SDL_FINGERDOWN, 4, 0.84f, 0.80f);
    ok &= check("show after hidden input change");
    width = 319;
    height = 223;
    ok &= check("resize");
    finger(SDL_FINGERDOWN, 3, 0.20f, 0.72f);
    ok &= check("first D-pad press after resize", true);
    cache.reset();
    ok &= check("reset");
    touch.release_all_inputs();
    ok &= check("first release after pressed allocation", true);
    touch.release_textures();
    cache.reset();
    return ok;
}

bool touch_pacing(gex::VideoWindow &window, SDL_Renderer *renderer, gex::FrameView frame) {
    auto &touch = gex::sdl::touch_overlay();
    touch.notify_non_touch_input();
    bool ok = window.present(frame);
    const auto check = [&](bool passed, const char *name) {
        if (!passed)
            std::fprintf(stderr, "Touch presentation timing: %s\n", name);
        ok &= passed;
    };
    auto previous = capture(renderer);
    SDL_Event event{};
    event.tfinger.fingerId = 99;
    event.tfinger.x = 0.84f;
    event.tfinger.y = 0.80f;
    for (auto type : {SDL_FINGERDOWN, SDL_FINGERMOTION, SDL_FINGERUP}) {
        event.type = type;
        if (type == SDL_FINGERMOTION)
            event.tfinger.x = 0.13f;
        check(SDL_PushEvent(&event) == 1 && window.pump(), "event delivery");
        check(capture(renderer) == previous, "gameplay input inserted an unscheduled repaint");
        check(window.present(frame), "scheduled presentation");
        const auto next = capture(renderer);
        if (type == SDL_FINGERDOWN)
            check(next != previous, "scheduled frame did not show touch controls");
        previous = next;
    }

    touch.open_editor();
    ok &= window.present(frame);
    event = {};
    event.type = SDL_FINGERDOWN;
    event.tfinger.fingerId = 100;
    event.tfinger.x = 0.13f;
    event.tfinger.y = 0.72f;
    check(SDL_PushEvent(&event) == 1 && window.pump(), "editor selection");
    previous = capture(renderer);
    event.type = SDL_FINGERMOTION;
    event.tfinger.x = 0.18f;
    check(SDL_PushEvent(&event) == 1 && window.pump() && capture(renderer) != previous, "editor drag feedback");
    event = {};
    event.type = SDL_KEYDOWN;
    event.key.keysym.sym = SDLK_ESCAPE;
    check(SDL_PushEvent(&event) == 1 && window.pump() && !touch.editing(), "editor close");
    previous = capture(renderer);
    check(window.present(frame) && capture(renderer) == previous, "editor close feedback");

    touch.notify_non_touch_input();
    ok &= window.present(frame);
    previous = capture(renderer);
    gGraphicsRedrawRequested = 2;
    event = {};
    event.type = SDL_FINGERDOWN;
    event.tfinger.fingerId = 99;
    event.tfinger.x = 0.84f;
    event.tfinger.y = 0.80f;
    check(SDL_PushEvent(&event) == 1 && window.pump() && capture(renderer) != previous, "frozen-frame feedback");
    gGraphicsRedrawRequested = 0;
    touch.release_all_inputs();
    touch.notify_non_touch_input();
    return ok;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2)
        return 2;
    SDL_setenv("HOME", argv[1], 1);
    SDL_setenv("XDG_DATA_HOME", argv[1], 1);
    SDL_setenv("APPDATA", argv[1], 1);
    if (!gex_platform_touch_layout_write("v1\n", 3))
        return 1;
    SDL_SetMainReady();
    auto *settings = gex_settings_mut();
    settings->renderer_api = static_cast<int>(gex::GraphicsApi::software);
    settings->output_mode = GEX_OUTPUT_WINDOWED;
    settings->aspect_ratio = GEX_ASPECT_ORIGINAL;
    settings->windowed_scale = 3;
    settings->vsync = 0;
    settings->scaling_filter = GEX_SCALING_SHARP_BILINEAR;
    settings->upscale_filter = GEX_UPSCALE_NONE;
    settings->deband = 0;
    auto window = gex::VideoWindow::create();
    if (!window) {
        std::fprintf(stderr, "Window: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Renderer *renderer = nullptr;
    for (Uint32 id = 1; id < 64 && !renderer; ++id)
        if (auto *native_window = SDL_GetWindowFromID(id))
            renderer = SDL_GetRenderer(native_window);
    if (!renderer) {
        std::fprintf(stderr, "Renderer: %s\n", SDL_GetError());
        return 1;
    }
    constexpr int width = 320, height = 224;
    std::vector<std::uint16_t> pixels(width * height);
    for (unsigned i = 0; i < pixels.size(); ++i)
        pixels[i] = (i * 193) & 0x7fff;
    const gex::FrameView frame{pixels.data(), width, width};
    bool passed = true;
    window->pump();
    SDL_Event key{};
    key.type = SDL_KEYDOWN;
    key.key.keysym.sym = SDLK_a;
    SDL_PushEvent(&key);
    passed &= window->wait_for_input(100) && window->pump() && (window->keyboard().async_state('A') & 0x8000);
    for (int filter : {GEX_UPSCALE_NONE, GEX_UPSCALE_SCALE2X, GEX_UPSCALE_XBRZ}) {
        window->set_upscale_filter(filter);
        window->set_deband(1);
        passed &= window->present(frame);
        const auto initial = capture(renderer);
        passed &= !initial.empty() && window->present(frame) && capture(renderer) == initial;
        SDL_Event reset{};
        reset.type = SDL_RENDER_TARGETS_RESET;
        SDL_PushEvent(&reset);
        passed &= window->pump() && window->present(frame) && capture(renderer) == initial;
        // Switching source textures must not reuse the movie's sharp-bilinear target.
        std::vector<std::uint32_t> movie(width * height, 0xff00ff00);
        passed &= window->present_rgb({movie.data(), width * 4, width, height, false});
        passed &= window->present(frame) && capture(renderer) == initial;
        pixels[width * 50 + 50] ^= 0x7fff;
        passed &= window->present(frame);
        const auto changed = capture(renderer);
        passed &= changed != initial;
        pixels[width * 50 + 50] ^= 0x7fff;
        passed &= window->present(frame) && capture(renderer) == initial;
    }
    SDL_Event device_reset{};
    device_reset.type = SDL_RENDER_DEVICE_RESET;
    SDL_PushEvent(&device_reset);
    passed &= window->pump() && window->present(frame) && !capture(renderer).empty();
    for (int count : {28, 32, 36}) {
        const auto &mesh = gex::sdl::circle_geometry(count);
        for (int i = 0; i < count; ++i) {
            const float angle = 2.0f * 3.14159265358979323846f * i / count;
            passed &= mesh.points[i].x == std::cos(angle) && mesh.points[i].y == std::sin(angle);
            const int next = (i + 1) % count;
            const int reference[]{i * 2, i * 2 + 1, next * 2 + 1, i * 2, next * 2 + 1, next * 2};
            for (int j = 0; j < 6; ++j)
                passed &= mesh.ring_indices[i * 6 + j] == reference[j];
        }
    }
    const auto check = [&](bool success, const char *name) {
        if (!success)
            std::fprintf(stderr, "SDL presentation regression: %s\n", name);
        passed &= success;
    };
    check(passed, "base presentation and circle geometry");
    check(touch_pacing(*window, renderer, frame), "touch scheduling");
    check(touch_cache(renderer), "touch visual revisions");
    check(touch_damage_cache(), "default control-state cache");
    check(touch_damage_cache("v1\n"
                             "1 dpad 0.13 0.72 1\n"
                             "2 jump 0.84 0.80 1.137\n"
                             "3 whip 0.74 0.65 0.953\n"
                             "4 lash 0.91 0.63 1\n"
                             "5 run 0.83 0.47 1\n"
                             "6 pause 0.5 0.08 1\n"
                             "7 jump 0.80 0.75 1.35\n"
                             "8 whip 0.76 0.80 1.17\n"
                             "9 dpad 0.995 0.99 0.5\n"
                             "10 pause 0.13 0.52 1\n"),
          "overlapping control-state cache");
    check(touch_damage_cache("v1\n"
                             "1 stick 0.13 0.72 1\n"
                             "2 jump 0.84 0.80 1\n"
                             "3 whip 0.74 0.65 1\n",
                             true),
          "stick control-state cache");
    std::puts(passed ? "Cached SDL presentation and touch geometry PASS" : "Cached SDL presentation failed");
    return passed ? 0 : 1;
}
