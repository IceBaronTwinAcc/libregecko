#include "gex/engine/audio_api.h"
#include "gex/engine/sound_worker.h"

namespace {

bool update_native_volume(int setting, int muted, int &current) {
    const int level = setting ? (setting * 5 - 500) * 5 : muted;
    const bool changed = level != current;
    current = level;
    return changed;
}

} // namespace

// --- set_music_volume ---
extern "C" {
void SetMusicVolume(int volumeSetting, int applyImmediately) {
    if (auto *backend = gex::active_sound_engine()) {
        const bool changed = update_native_volume(volumeSetting, -10000, gMusicPlaybackVolume);
        backend->set_music_volume(volumeSetting);
        if (volumeSetting && applyImmediately && changed)
            backend->play_preview_sound(0x158, gMusicPlaybackVolume);
        return;
    }
    const gex::AudioStreamGuard lock;
    if (volumeSetting != 0) {
        int newVolume = (volumeSetting * 5 - 500) * 5;
        if (newVolume != gMusicPlaybackVolume) {
            gMusicPlaybackVolume = newVolume;
            if (applyImmediately != 0) {
                SND_PlayPreviewSound(0x158, newVolume);
                return;
            }
        }
    } else {
        gMusicPlaybackVolume = -10000;
    }
}
}

// --- set_sound_effect_volume ---
extern "C" {
void SetSoundEffectVolume(int volume, int applyNow) {
    if (auto *backend = gex::active_sound_engine()) {
        const bool changed = update_native_volume(volume, -10000, gSoundEffectsVolume);
        backend->set_sfx_volume(volume);
        if (volume && applyNow && changed)
            backend->play_preview_sound(0xe3, gSoundEffectsVolume);
        return;
    }
    if (volume != 0) {
        int newVolume = (volume * 5 - 500) * 5;
        if (gSoundEffectsVolume != newVolume) {
            gSoundEffectsVolume = newVolume;
            if (applyNow != 0) {
                SND_PlayPreviewSound(0xe3, newVolume);
                return;
            }
        }
    } else {
        gSoundEffectsVolume = (int)0xffffd8f0;
    }
}
}

// --- set_voice_volume ---
extern "C" {

void SND_PlayPreviewSound(int, int);
void SetVoiceVolume(int volumeSetting, int applyImmediately) {
    if (auto *backend = gex::active_sound_engine()) {
        const bool changed = update_native_volume(volumeSetting, -10000, voice_playback_state);
        gAudioVoiceEffectsPlaybackEnabled = volumeSetting != 0;
        backend->set_voice_volume(volumeSetting);
        if (volumeSetting && applyImmediately && changed)
            backend->play_preview_sound(0x76, voice_playback_state);
        return;
    }
    const gex::AudioStreamGuard lock;
    int newVolume;
    if (volumeSetting != 0) {
        newVolume = (volumeSetting * 5 - 500) * 5;
        gAudioVoiceEffectsPlaybackEnabled = 1;
        if (voice_playback_state != newVolume && (voice_playback_state = newVolume, applyImmediately != 0)) {
            SND_PlayPreviewSound(0x76, newVolume);
        }
    } else {
        voice_playback_state = 0xffffd8f0;
        gAudioVoiceEffectsPlaybackEnabled = 0;
    }
}
}
