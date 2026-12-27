#include "gex/engine/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/music_stream.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/audio.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include <algorithm>
#include <cmath>

namespace {
int g_music_pause_fade_gain = 256;
bool g_music_pause_fading = false;

int compute_effective_music_volume() {
    if (gMusicPlaybackVolume <= -10000 || g_music_pause_fade_gain <= 0)
        return -10000;
    if (g_music_pause_fade_gain >= 256)
        return gMusicPlaybackVolume;
    const int delta = static_cast<int>(std::lround(2000.0 * std::log10(g_music_pause_fade_gain / 256.0)));
    return std::max(-10000, gMusicPlaybackVolume + delta);
}
} // namespace

extern "C" int gex_music_effective_volume(void) {
    return compute_effective_music_volume();
}

extern "C" int gex_music_pause_fading(void) {
    return g_music_pause_fading ? 1 : 0;
}

extern "C" void gex_music_set_pause_fade(int gain, int fading) {
    gain = std::clamp(gain, 0, 256);
    if (gex::active_sound_engine()) {
        g_music_pause_fade_gain = gain;
        g_music_pause_fading = fading != 0;
        return;
    }
    const gex::AudioStreamGuard lock;
    g_music_pause_fade_gain = gain;
    g_music_pause_fading = fading != 0;
    gex_notify_audio_stream();
    const int volume = compute_effective_music_volume();
    if (gMusicAppliedVolume != volume) {
        gMusicAppliedVolume = volume;
        if (music_stream_audio_buffer)
            audio_volume(music_stream_audio_buffer, volume);
    }
}

// --- music_clear_stream_wait_flag ---
extern "C" void music_clear_stream_wait_flag() {
    if (auto *backend = gex::active_sound_engine()) {
        backend->pause_music(false);
        return;
    }
    const gex::AudioStreamGuard lock;
    gMusicPlaybackPaused = 0;
    gex_notify_audio_stream();
}

// --- music_is_disabled_or_buffer_released ---
extern "C" int music_is_disabled_or_buffer_released() {
    if (auto *backend = gex::active_sound_engine())
        return !gAudioMusicPlaybackEnabled || !backend->music_active();
    const gex::AudioStreamGuard lock;
    if (gAudioMusicPlaybackEnabled != 0 && music_stream_audio_buffer != 0)
        return 0;
    return 1;
}

// --- music_readiness_stub ---
extern "C" {
extern "C" int music_readiness_stub() {
    return 1;
}
}

// --- music_wait_for_stream_idle ---

extern "C" void music_wait_for_stream_idle(void) {
    if (auto *backend = gex::active_sound_engine()) {
        backend->pause_music(true);
        return;
    }
    {
        const gex::AudioStreamGuard lock;
        g_music_pause_fading = false;
        gMusicPlaybackPaused = 1;
        gex_notify_audio_stream();
    }
    gex_wait_audio_stream([] { return !gMusicStreamReady || gAudioWorkerStopRequested; });
}
