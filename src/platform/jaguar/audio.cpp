#include "cartridge.h"
#include "gex/platform/audio.h"
#include "gex/engine/sound_worker.h"

namespace {
class SilentAudio final : public gex::SoundEngineBackend {
  public:
    bool open_sound_bank() override {
        return true;
    }
    void init() override {}
    void deinit() override {}
    void destroy() override {}
    void play_sfx(int, int, int, int) override {}
    void play_preview_sound(int, int) override {}
    void queue_voice(int) override {}
    void reset_voice() override {}
    bool voice_busy() const override {
        return false;
    }
    void queue_music(int) override {}
    void play_music() override {}
    void play_music_once() override {}
    void stop_music() override {}
    void pause_music(bool) override {}
    bool music_active() const override {
        return false;
    }
    void set_sfx_volume(int) override {}
    void set_voice_volume(int) override {}
    void set_music_volume(int) override {}
};
SilentAudio sound;
} // namespace

void gex::jaguar::initialize_silent_audio() {
    gex::bind_sound_engine(&sound);
}
bool gex_start_audio_thread(void (*)()) {
    return false;
}
void gex_join_audio_thread() {}
void gex_lock_audio_stream() {}
void gex_unlock_audio_stream() {}
void gex_notify_audio_stream() {}
void gex_wait_audio_stream(bool (*)()) {}

int audio_open(AudioDevice **out) {
    if (out)
        *out = nullptr;
    return -1;
}
void audio_release(AudioDevice *) {}
void audio_release(AudioBuffer *) {}
int audio_create(AudioDevice *, std::uint32_t, std::uint32_t, AudioBuffer **out) {
    if (out)
        *out = nullptr;
    return -1;
}
int audio_status(AudioBuffer *, std::uint32_t *flags) {
    if (flags)
        *flags = 0;
    return -1;
}
int audio_position(AudioBuffer *, std::uint32_t *, std::uint32_t *) {
    return -1;
}
int audio_upload(AudioBuffer *, std::uint32_t, const void *, std::uint32_t, bool) {
    return -1;
}
int audio_map(AudioBuffer *, std::uint32_t, std::uint32_t, void **, std::uint32_t *, void **, std::uint32_t *, bool) {
    return -1;
}
int audio_unmap(AudioBuffer *, void *, std::uint32_t, void *, std::uint32_t) {
    return -1;
}
int audio_play(AudioBuffer *, bool) {
    return -1;
}
int audio_seek(AudioBuffer *, std::uint32_t) {
    return -1;
}
int audio_volume(AudioBuffer *, std::int32_t) {
    return -1;
}
int audio_pan(AudioBuffer *, std::int32_t) {
    return -1;
}
int audio_stop(AudioBuffer *) {
    return -1;
}
void audio_set_master_volume(int) {}
bool audio_retry_open(const char *, const char *) {
    return false;
}
