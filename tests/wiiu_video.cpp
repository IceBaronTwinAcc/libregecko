#include "gex/game/settings.h"
#include "gex/platform/pixel_scaler.h"
#include "gex/platform/video.h"

#include <SDL.h>
#include <coreinit/core.h>
#include <gx2/event.h>

#include <cstdio>
#include <vector>

extern "C" __attribute__((noinline)) void gex_wiiu_video_test_complete(int result, unsigned cores) {
    std::printf("Wii U video test: result=%d cores=%u\n", result, cores);
}

int main() {
    SDL_SetHintWithPriority(SDL_HINT_AUDIODRIVER, "dummy", SDL_HINT_OVERRIDE);
    auto *settings = gex_settings_mut();
    settings->aspect_ratio = GEX_ASPECT_ORIGINAL;
    settings->image_fit = GEX_IMAGE_FIT_CROP;
    settings->vsync = 0;
    settings->scaling_filter = GEX_SCALING_NEAREST;
    settings->upscale_filter = GEX_UPSCALE_NONE;
    settings->deband = 0;
    auto window = gex::VideoWindow::create();
    SDL_Renderer *renderer = nullptr;
    for (Uint32 id = 1; id < 64 && !renderer; ++id)
        if (auto *native_window = SDL_GetWindowFromID(id))
            renderer = SDL_GetRenderer(native_window);
    bool passed = window && renderer;
    constexpr int width = 320, height = 224;
    if (passed) {
        for (int filter : {GEX_SCALING_NEAREST, GEX_SCALING_SHARP_BILINEAR}) {
            window->set_scaling_filter(filter);
            for (std::uint32_t color : {0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xff7f7f7fu, 0xff194fa6u}) {
                std::vector<std::uint32_t> pixels(width * height, color);
                passed &= window->present_rgb({pixels.data(), width * 4, width, height, false});
                GX2DrawDone();
                const SDL_Rect sample{0, 0, 1, 1};
                std::uint32_t actual{};
                passed &= SDL_RenderReadPixels(renderer, &sample, SDL_PIXELFORMAT_ARGB8888, &actual, 4) == 0;
                std::printf("filter=%d expected=%08x actual=%08x\n", filter, color, actual);
                passed &= actual == color;
            }
        }
        std::vector<std::uint32_t> pixels(width * height), serial(width * height), parallel(width * height);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
                pixels[y * width + x] = 0xff000000u | ((x & 255u) << 16) | ((y & 255u) << 8) | ((x + y) & 255u);
        gex::deband_frame(pixels.data(), width, height, serial.data(), false);
        gex::deband_frame(pixels.data(), width, height, parallel.data(), true);
        passed &= serial == parallel;
        std::vector<std::uint32_t> serial_scaled(width * height * 4), parallel_scaled(width * height * 4);
        passed &= gex::upscale_2x(GEX_UPSCALE_XBRZ, serial.data(), width, height, serial_scaled.data(), false);
        passed &= gex::upscale_2x(GEX_UPSCALE_XBRZ, parallel.data(), width, height, parallel_scaled.data(), true);
        passed &= serial_scaled == parallel_scaled;
    }
    gex_wiiu_video_test_complete(passed ? 0 : 1, OSGetCoreCount());
    SDL_TLSCleanup();
    window.reset();
    SDL_Quit();
    return passed ? 0 : 1;
}
