#include "gex/platform/pixel_scaler.h"
#include "gex/game/settings.h"
#include "thread_local.h"

#include <SDL.h>
#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

namespace {
std::atomic<int> destroyed{0};
std::atomic<int> core_queries{0};

struct State {
    explicit State(int initial) : value(initial) {}
    ~State() {
        ++destroyed;
    }
    int value;
};
} // namespace

extern "C" unsigned OSGetCoreCount() {
    ++core_queries;
    return 3;
}

int main() {
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_TIMER) != 0)
        return 1;
    bool passed = true;
    {
        gex::SdlThreadLocal<State> storage;
        auto &main_state = storage.get(12);
        passed &= &main_state == &storage.get(99) && main_state.value == 12;
        std::atomic<bool> isolated{false};
        std::thread thread([&] {
            auto &worker_state = storage.get(34);
            isolated = &worker_state != &main_state && worker_state.value == 34 && &worker_state == &storage.get(99);
            worker_state.value = 56;
            SDL_TLSCleanup();
        });
        thread.join();
        passed &= isolated && main_state.value == 12 && destroyed == 1;
        SDL_TLSCleanup();
        passed &= destroyed == 2;
    }
    constexpr int width = 128, height = 128;
    std::vector<std::uint32_t> source(width * height), debanded(width * height), filtered(width * height * 4);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            source[y * width + x] = 0xff000000U | ((x * 3U) << 16) | ((y * 3U) << 8) | ((x + y) & 255U);
    gex::deband_frame(source.data(), width, height, debanded.data(), false);
    for (int filter : {GEX_UPSCALE_XBRZ, GEX_UPSCALE_SCALE2X}) {
        passed &= gex::upscale_2x(filter, debanded.data(), width, height, filtered.data(), false);
        std::atomic<bool> matched{false};
        std::thread thread([&] {
            std::vector<std::uint32_t> parallel_debanded(width * height), parallel_filtered(width * height * 4);
            gex::deband_frame(source.data(), width, height, parallel_debanded.data());
            matched = gex::upscale_2x(filter, parallel_debanded.data(), width, height, parallel_filtered.data()) &&
                      parallel_debanded == debanded && parallel_filtered == filtered;
            SDL_TLSCleanup();
        });
        thread.join();
        passed &= matched;
    }
    passed &= core_queries > 0;
    SDL_TLSCleanup();
    SDL_Quit();
    std::puts(passed ? "SDL TLS isolation, cleanup and parallel filters PASS" : "SDL TLS/filter failure");
    return passed ? 0 : 1;
}
