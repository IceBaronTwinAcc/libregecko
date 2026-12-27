#include "gex/game/settings.h"
#include "gex/platform/video.h"
#include "../src/platform/sdl2/circle_geometry.h"

#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <vector>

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
} // namespace

int main() {
    SDL_SetMainReady();
    auto *settings = gex_settings_mut();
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
    std::puts(passed ? "Cached SDL presentation and touch geometry PASS" : "Cached SDL presentation failed");
    return passed ? 0 : 1;
}
