#include "../src/platform/dreamcast/pal_frame_pacer.h"

#include <chrono>
#include <cstdio>

extern "C" {
extern int gTimerCurrentFrameCount;
int UpdateTimer();
}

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
    for (int tick = 0; tick < 4; ++tick)
        UpdateTimer();
    if (static_cast<unsigned>(gTimerCurrentFrameCount) - initial != 132 ||
        steady_clock::now() - begin < milliseconds(120)) {
        std::fputs("recovered timer did not advance on the host's millisecond schedule\n", stderr);
        return 1;
    }
}
