#include <chrono>
#include <cstdio>

extern "C" {
extern int gTimerCurrentFrameCount;
int UpdateTimer();
}

int main() {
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
