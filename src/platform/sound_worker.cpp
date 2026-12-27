#include "gex/engine/sound_worker.h"
#ifdef GEX_DC_FRAME_DIAGNOSTICS
#include "dreamcast/frame_diagnostics.h"
#endif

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
void gex_notify_audio_stream() {}
void gex_wait_audio_stream(bool (*ready)()) {
    while (!ready())
        gex_sleep(1);
}

void gex_pump_sound_worker() {
    if (!wasm_audio_worker_active)
        return;
    const uint32_t now = gex_milliseconds();
    if (wasm_last_audio_step_ms != 0 && (now - wasm_last_audio_step_ms) < 25u)
        return;
    wasm_last_audio_step_ms = now;
    gex_sound_worker_step_once();
}
#elif defined(GEX_UWP)
#include <windows.h>

namespace {
SRWLOCK stream_lock = SRWLOCK_INIT;
CONDITION_VARIABLE stream_changed = CONDITION_VARIABLE_INIT;
HANDLE stream_thread = nullptr;

DWORD WINAPI audio_thread_trampoline(LPVOID param) {
    auto entry = reinterpret_cast<void (*)()>(param);
    if (entry)
        entry();
    return 0;
}
} // namespace

bool gex_start_audio_thread(void (*entry)()) {
    if (stream_thread != nullptr)
        return false;
    stream_thread = CreateThread(nullptr, 0, audio_thread_trampoline, reinterpret_cast<LPVOID>(entry), 0, nullptr);
    return stream_thread != nullptr;
}

void gex_join_audio_thread() {
    if (stream_thread != nullptr) {
        WaitForSingleObjectEx(stream_thread, INFINITE, FALSE);
        CloseHandle(stream_thread);
        stream_thread = nullptr;
    }
}

void gex_lock_audio_stream() {
    AcquireSRWLockExclusive(&stream_lock);
}

void gex_unlock_audio_stream() {
    ReleaseSRWLockExclusive(&stream_lock);
}
void gex_notify_audio_stream() {
    WakeAllConditionVariable(&stream_changed);
}
void gex_wait_audio_stream(bool (*ready)()) {
    AcquireSRWLockExclusive(&stream_lock);
    while (!ready())
        SleepConditionVariableSRW(&stream_changed, &stream_lock, INFINITE, 0);
    ReleaseSRWLockExclusive(&stream_lock);
}
#else
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <thread>

namespace {
std::mutex stream_mutex;
std::condition_variable stream_changed;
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
#ifdef GEX_DC_FRAME_DIAGNOSTICS
    gex::dc::FrameWorkScope profile{gex::dc::FrameWork::audio_lock};
#endif
    stream_mutex.lock();
}
void gex_unlock_audio_stream() {
    stream_mutex.unlock();
}
void gex_notify_audio_stream() {
    stream_changed.notify_all();
}
void gex_wait_audio_stream(bool (*ready)()) {
    std::unique_lock<std::mutex> lock(stream_mutex);
    stream_changed.wait(lock, ready);
}
#endif
