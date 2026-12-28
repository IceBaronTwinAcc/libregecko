#include "../src/platform/dreamcast/pal_frame_pacer.h"
#include "gex/engine/render_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/renderer.h"
#include "gex/game/settings.h"

#include <chrono>
#include <cstdio>
#include <ctime>

extern "C" {
extern int gTimerCurrentFrameCount;
int CEL_PresentInterpolatedHalfStep();
int UpdateTimer();
}

namespace {
class DirectRenderer final : public gex::RendererBackend {
  public:
    explicit DirectRenderer(unsigned blocking_ms) : blocking_ms_(blocking_ms) {}
    bool upload_vram(Rect16, const void *, VramPixelEncoding) override {
        return true;
    }
    void submit_packet_chain(int) override {}
    bool uses_direct_submission() const override {
        return true;
    }
    int present() override {
        if (blocking_ms_)
            gex_sleep(blocking_ms_);
        return 1;
    }
    int present_half_step() override {
        ++half_steps;
        return present();
    }
    unsigned half_steps{};

  private:
    unsigned blocking_ms_;
};

bool check_direct_pacing(unsigned blocking_ms) {
    DirectRenderer renderer(blocking_ms);
    gex::bind_renderer(&renderer);
    gex_settings_mut()->framerate_60 = 1;
    gGraphicsRedrawRequested = gGraphicsFlushSuppressed = 0;
    gTimerCurrentFrameCount = gex_milliseconds();
    const auto initial = static_cast<unsigned>(gTimerCurrentFrameCount);
    const auto start = std::chrono::steady_clock::now();
    for (unsigned tick = 0; tick < 6; ++tick) {
        CEL_PresentInterpolatedHalfStep();
        UpdateTimer();
        renderer.present();
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    gex::bind_renderer(nullptr);
    return renderer.half_steps > 0 && static_cast<unsigned>(gTimerCurrentFrameCount) - initial == 200 &&
           elapsed >= std::chrono::milliseconds(180);
}
} // namespace

int main() {
    gex::dc::PalFramePacer pal;
    std::uint32_t field = 100;
    for (int second = 0; second < 2; ++second) {
        const auto start = field;
        int half_steps = 0;
        for (int tick = 0; tick < 30; ++tick) {
            half_steps += pal.begin(field);
            while (pal.waiting(field))
                ++field;
        }
        if (field - start != 50 || half_steps != 20)
            return 1;
    }
    // Resume after a pause, then carry a deadline across counter wrap.
    field = UINT32_MAX;
    if (pal.begin(field) || !pal.waiting(field) || pal.waiting(0))
        return 1;
    if (!pal.begin(0) || !pal.waiting(1) || pal.waiting(2) || pal.waiting(3))
        return 1;

    using namespace std::chrono;
    if (UpdateTimer() != 1 || gTimerCurrentFrameCount == 0) {
        std::fputs("recovered timer did not initialize from the host clock\n", stderr);
        return 1;
    }

    const auto initial = static_cast<unsigned>(gTimerCurrentFrameCount);
    const auto begin = steady_clock::now();
    const auto cpu_begin = std::clock();
    for (int tick = 0; tick < 4; ++tick)
        UpdateTimer();
    if (static_cast<unsigned>(gTimerCurrentFrameCount) - initial != 133 ||
        steady_clock::now() - begin < milliseconds(120)) {
        std::fputs("recovered timer did not advance on the host's millisecond schedule\n", stderr);
        return 1;
    }
    const auto elapsed = steady_clock::now() - begin;
    const double cpu_seconds = double(std::clock() - cpu_begin) / CLOCKS_PER_SEC;
#ifndef _WIN32
    // The Windows CRT clock measures elapsed time, not process CPU time.
    if (cpu_seconds > duration<double>(elapsed).count() * 0.5) {
        std::fputs("Frame pacing consumed CPU instead of blocking\n", stderr);
        return 1;
    }
#else
    (void)elapsed;
    (void)cpu_seconds;
#endif
    const auto before_past_wait = steady_clock::now();
    gex_wait_until(gex_milliseconds() - 1);
    if (steady_clock::now() - before_past_wait > milliseconds(20))
        return 1;
    if (!check_direct_pacing(0) || !check_direct_pacing(4)) {
        std::fputs("Direct GPU presentation changed the 30 Hz simulation cadence\n", stderr);
        return 1;
    }
}
