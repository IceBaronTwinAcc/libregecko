#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#ifdef __EMSCRIPTEN__
#include "gex/engine/sound_worker.h"
#include <emscripten/emscripten.h>
#endif

#include <chrono>
#ifndef __EMSCRIPTEN__
#include <thread>
#endif

uint32_t gex_milliseconds() {
    using namespace std::chrono;
    return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

uint32_t gex_worker_milliseconds() {
    return gex_milliseconds();
}

void gex_sleep(uint32_t milliseconds) {
#ifdef __EMSCRIPTEN__
    gex_pump_sound_worker();
    emscripten_sleep(milliseconds);
#else
    if (milliseconds == 0) {
        std::this_thread::yield();
    } else {
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
    }
#endif
}
