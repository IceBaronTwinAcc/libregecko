#include "gex/engine/render_api.h"
#include "gex/engine/font.h"
#include "gex/game/pause_menu.h"
#include "gex/game/settings.h"
#include "gex/platform/input.h"
#include "gex/platform/renderer.h"
#include "gex/platform/timer.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

extern "C" {
extern int gTimerCurrentFrameCount;
extern volatile int gGameMainLoopState;
int CEL_PresentInterpolatedHalfStep();
int UpdateTimer();
void draw_cache_initialize();
void graphics_reset_draw_packet_pool();
}

namespace {
std::uint32_t now;

struct Renderer final : gex::RendererBackend {
    std::vector<std::uint32_t> presentations;
    unsigned work_ms{};
    bool fixed{};
    bool deferred{};
    std::uint32_t half_deadline{};
    std::uint32_t full_deadline{};

    bool upload_vram(Rect16, const void *, VramPixelEncoding) override {
        return true;
    }
    void submit_packet_chain(int) override {}
    bool uses_direct_submission() const override {
        return true;
    }
    bool paces_game_ticks() const override {
        return fixed;
    }
    int present() override {
        now += work_ms;
        if (deferred && full_deadline) {
            gex_wait_until(full_deadline);
            full_deadline = 0;
        }
        presentations.push_back(now);
        return 1;
    }
    int present_half_step() override {
        if (deferred) {
            now += work_ms;
            gex_wait_until(half_deadline);
            presentations.push_back(now);
            return 1;
        }
        return present();
    }
    bool set_half_step_deadline(std::uint32_t deadline) override {
        half_deadline = deadline;
        return deferred;
    }
    bool set_full_step_deadline(std::uint32_t deadline) override {
        full_deadline = deadline;
        return deferred;
    }
};

struct MenuInput final : gex::InputBackend {
    Renderer &renderer;
    explicit MenuInput(Renderer &renderer) : renderer(renderer) {}
    gex::InputFrame poll(bool) override {
        if (renderer.presentations.size() >= 60)
            gGameMainLoopState = 1;
        return {};
    }
};

void reset(Renderer &renderer, bool fast) {
    now = 1000;
    gTimerCurrentFrameCount = 0;
    gGameMainLoopState = 0;
    gGraphicsRedrawRequested = gGraphicsFlushSuppressed = 0;
    gex_settings_mut()->framerate_60 = fast;
    gex::bind_renderer(&renderer);
    UpdateTimer();
}

bool game_cadence(bool fast, bool frozen, bool late, std::uint32_t start) {
    Renderer renderer;
    reset(renderer, fast);
    now = start;
    gTimerCurrentFrameCount = 0;
    UpdateTimer();
    gGraphicsRedrawRequested = frozen ? 2 : 0;
    unsigned half_steps{};
    for (unsigned tick = 0; tick < 60; ++tick) {
        now += late ? 26 : tick % 7;
        half_steps += CEL_PresentInterpolatedHalfStep() != 0;
        UpdateTimer();
        renderer.present();
    }
    gex::bind_renderer(nullptr);
    const unsigned expected_halves = fast && !frozen && !late ? 60 : 0;
    bool ok = now - start == 2000 && half_steps == expected_halves;
    auto previous = start;
    for (auto presented : renderer.presentations) {
        const auto interval = presented - previous;
        ok &= expected_halves ? interval >= 16 && interval <= 17 : interval >= 33 && interval <= 34;
        previous = presented;
    }
    if (!ok)
        std::fprintf(stderr, "Game cadence fast=%d frozen=%d late=%d: %u ms, %u half steps\n", fast, frozen, late,
                     now - start, half_steps);
    return ok;
}

bool pause_cadence(unsigned work_ms, bool fixed) {
    Renderer renderer;
    renderer.work_ms = work_ms;
    renderer.fixed = fixed;
    reset(renderer, true);
    MenuInput input(renderer);
    gex::bind_input_backend(&input);
    unsigned char palette[36]{};
    palette[2] = palette[3] = 0xff;
    GexFont font{palette + 4, nullptr, 1, 0, 0};
    gGraphicsTxtStateFlag = &font;
    draw_cache_initialize();
    graphics_reset_draw_packet_pool();
    int tail = 0xffffff;
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = &tail;
    gGraphicsGraphicsPrepareBackgroundPacketsPointer = &tail;
    gGraphicsFrameRedrawPending = 1;
    gex::menu::run_pause_menu();
    gex::bind_input_backend(nullptr);
    gex::bind_renderer(nullptr);
    gGraphicsGraphicsQueueSpriteDrawPacketsTable = nullptr;
    gGraphicsGraphicsPrepareBackgroundPacketsPointer = nullptr;
    gGraphicsTxtStateFlag = nullptr;
    gGraphicsRedrawRequested = 0;
    gGameMainLoopState = 0;
    bool ok = renderer.presentations.size() == 60;
    for (std::size_t i = 1; i < renderer.presentations.size(); ++i) {
        const auto interval = renderer.presentations[i] - renderer.presentations[i - 1];
        ok &= fixed ? interval == work_ms : interval >= 16 && interval <= 17;
    }
    if (!ok)
        std::fprintf(stderr, "Pause cadence fixed=%d work=%u: %zu frames in %u ms\n", fixed, work_ms,
                     renderer.presentations.size(), now - 1000);
    return ok;
}

bool prepared_midpoints(std::uint32_t start) {
    Renderer renderer;
    renderer.deferred = true;
    reset(renderer, true);
    now = start;
    gTimerCurrentFrameCount = 0;
    UpdateTimer();
    bool ok = true;
    for (unsigned tick = 0; tick < 60; ++tick) {
        now += 4;
        renderer.work_ms = tick % 9;
        ok &= CEL_PresentInterpolatedHalfStep() != 0;
        UpdateTimer();
        renderer.work_ms = (tick * 5) % 9;
        renderer.present();
    }
    auto previous = start;
    for (auto presented : renderer.presentations) {
        const auto interval = presented - previous;
        ok &= interval >= 16 && interval <= 17;
        previous = presented;
    }
    ok &= renderer.presentations.size() == 120 && now - start == 2000;
    gex::bind_renderer(nullptr);
    if (!ok)
        std::fputs("Midpoint preparation was added after the presentation deadline\n", stderr);
    return ok;
}
} // namespace

std::uint32_t gex_milliseconds() {
    return now;
}

std::uint32_t gex_worker_milliseconds() {
    return now;
}

void gex_sleep(std::uint32_t milliseconds) {
    now += milliseconds;
}

void gex_debug_break() {
    std::abort();
}

int main() {
    bool ok = true;
    ok &= prepared_midpoints(1000);
    ok &= prepared_midpoints(UINT32_MAX - 1000u);
    for (auto start : {1000u, UINT32_MAX - 1000u})
        for (bool fast : {false, true}) {
            ok &= game_cadence(fast, false, false, start);
            ok &= game_cadence(fast, true, false, start);
            ok &= game_cadence(fast, false, true, start);
        }
    ok &= pause_cadence(0, false);
    ok &= pause_cadence(4, false);
    ok &= pause_cadence(16, true);
    std::printf("Fixed simulation and presentation cadence: %s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
