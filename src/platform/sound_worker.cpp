#include "gex/engine/sound_worker.h"

#ifdef __EMSCRIPTEN__
#include "gex/platform/timer.h"

extern "C" void gex_sound_worker_step_once(void);

namespace {
bool wasm_audio_worker_active = false;
uint32_t wasm_last_audio_step_ms = 0;
} // namespace

bool gex_start_audio_thread(void (*)(void)) {
    wasm_audio_worker_active = true;
    wasm_last_audio_step_ms = 0;
    return true;
}

void gex_join_audio_thread() {
    if (wasm_audio_worker_active) {
        gex_sound_worker_step_once();
        wasm_audio_worker_active = false;
    }
}

void gex_lock_audio_stream() {}
void gex_unlock_audio_stream() {}

void gex_pump_sound_worker() {
    if (!wasm_audio_worker_active)
        return;
    const uint32_t now = gex_milliseconds();
    if (wasm_last_audio_step_ms != 0 && (now - wasm_last_audio_step_ms) < 25u)
        return;
    wasm_last_audio_step_ms = now;
    gex_sound_worker_step_once();
}
#else
#include <mutex>
#include <system_error>
#include <thread>

namespace {
std::mutex stream_mutex;
std::thread stream_thread;
} // namespace

bool gex_start_audio_thread(void (*entry)()) {
    if (stream_thread.joinable())
        return false;
    try {
        stream_thread = std::thread(entry);
    } catch (const std::system_error &) {
        return false;
    }
    return true;
}

void gex_join_audio_thread() {
    if (stream_thread.joinable())
        stream_thread.join();
}

void gex_lock_audio_stream() {
    stream_mutex.lock();
}
void gex_unlock_audio_stream() {
    stream_mutex.unlock();
}
#endif
