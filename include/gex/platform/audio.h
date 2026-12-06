#pragma once

#include <cstdint>

struct AudioDevice;
struct AudioBuffer;

constexpr std::uint32_t audio_playing = 1u;
constexpr std::uint32_t audio_looping = 4u;

int audio_open(AudioDevice **result);
void audio_release(AudioDevice *device);
void audio_release(AudioBuffer *buffer);
int audio_create(AudioDevice *device, std::uint32_t bytes, std::uint32_t rate, AudioBuffer **result);
int audio_status(AudioBuffer *buffer, std::uint32_t *flags);
int audio_position(AudioBuffer *buffer, std::uint32_t *play, std::uint32_t *write);
// Write bytes at offset, wrapping at the end of the buffer. Returns zero on success.
int audio_upload(AudioBuffer *buffer, std::uint32_t offset, const void *data, std::uint32_t bytes,
                 bool recover = false);
int audio_map(AudioBuffer *buffer, std::uint32_t offset, std::uint32_t bytes, void **first, std::uint32_t *first_bytes,
              void **second, std::uint32_t *second_bytes, bool recover = false);
int audio_unmap(AudioBuffer *buffer, void *first, std::uint32_t first_bytes, void *second, std::uint32_t second_bytes);
int audio_play(AudioBuffer *buffer, bool loop);
int audio_seek(AudioBuffer *buffer, std::uint32_t position);
int audio_volume(AudioBuffer *buffer, std::int32_t level);
int audio_pan(AudioBuffer *buffer, std::int32_t balance);
int audio_stop(AudioBuffer *buffer);
void audio_set_master_volume(int percent);
bool audio_retry_open(const char *message, const char *title);

namespace gex {

class SoundEngineBackend {
  public:
    virtual ~SoundEngineBackend() = default;

    // True means the native bank is ready; false asks SFX_Open to load the legacy bank instead.
    virtual bool open_sound_bank() = 0;
    virtual void init() = 0;
    virtual void deinit() = 0;
    virtual void destroy() = 0;

    // Game sound ID and spatial volume/pan (unity volume = 128, centered pan = 0).
    // Pitch is the unconverted game argument (normally 0x40).
    virtual void play_sfx(int sound_id, int volume, int pan, int pitch) = 0;
    // Preview volume is attenuation in hundredths of a decibel.
    virtual void play_preview_sound(int sound_id, int volume) = 0;
    virtual void queue_voice(int voice_id) = 0;
    virtual void reset_voice() = 0;
    virtual bool voice_busy() const = 0; // Pending or playing.

    virtual void queue_music(int track_id) = 0;
    virtual void play_music() = 0;
    // MUS_StopMusic restarts the queued track without looping; MUS_Stop stops it immediately.
    virtual void play_music_once() = 0;
    virtual void stop_music() = 0;
    virtual void pause_music(bool paused) = 0;
    virtual bool music_active() const = 0; // Still active when paused.

    // Game option levels (0 is mute; 100 is full volume).
    virtual void set_sfx_volume(int level) = 0;
    virtual void set_voice_volume(int level) = 0;
    virtual void set_music_volume(int level) = 0;
};

// Non-owning. Bind before SFX_Open and leave bound through SND_Destroy.
// Change only while audio is shut down, on the game thread. Null selects the legacy engine.
void bind_sound_engine(SoundEngineBackend *backend);
SoundEngineBackend *active_sound_engine();

} // namespace gex
