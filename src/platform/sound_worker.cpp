#include "gex/engine/sound_worker.h"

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
