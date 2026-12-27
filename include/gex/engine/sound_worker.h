#pragma once

bool gex_start_audio_thread(void (*entry)());
void gex_join_audio_thread();
void gex_lock_audio_stream();
void gex_unlock_audio_stream();
void gex_notify_audio_stream();
void gex_wait_audio_stream(bool (*ready)());
#ifdef __EMSCRIPTEN__
void gex_pump_sound_worker();
#endif

namespace gex {
class AudioStreamGuard {
  public:
    AudioStreamGuard() {
        gex_lock_audio_stream();
    }
    ~AudioStreamGuard() {
        gex_unlock_audio_stream();
    }
    AudioStreamGuard(const AudioStreamGuard &) = delete;
    AudioStreamGuard &operator=(const AudioStreamGuard &) = delete;
};

void start_sound_worker();
void stop_sound_worker();
void set_sound_worker_enabled(bool enabled);
} // namespace gex
