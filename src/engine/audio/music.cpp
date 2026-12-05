#include "gex/engine/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/level_entry.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/audio.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include "gex/game/globals.h"
#include "gex/game/level_api.h"

// --- music_clear_stream_wait_flag ---
extern "C" void music_clear_stream_wait_flag() {
    if (auto *backend = gex::active_sound_engine()) {
        backend->pause_music(false);
        return;
    }
    const gex::AudioStreamGuard lock;
    gMusicPlaybackPaused = 0;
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

// --- music_stop_unless_level_reuses_track ---

extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void music_stop_unless_level_reuses_track(int forceStop) {
    int levelMusic;
    if (gLevelMusicLoadState) {
        levelMusic = gLevelEntryMetadataTable[gCurrentLevelIndex].rest[2];
        // Retain the active track across compatible level transitions to avoid restarting it.
        if (forceStop || levelMusic != gLevelMusicLoadState ||
            !(gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0x100)) {
            MUS_Stop();
            gLevelMusicLoadState = 0;
        }
    }
}
}

// --- music_wait_for_stream_idle ---

extern "C" void music_wait_for_stream_idle(void) {
    if (auto *backend = gex::active_sound_engine()) {
        backend->pause_music(true);
        return;
    }
    for (;;) {
        {
            const gex::AudioStreamGuard lock;
            gMusicPlaybackPaused = 1;
            if (!gMusicStreamReady)
                return;
        }
        gex_sleep(1);
    }
}
