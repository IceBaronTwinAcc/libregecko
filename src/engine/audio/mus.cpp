#include "gex/engine/audio_api.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include <cstdlib>
#include "gex/engine/music_stream.h"

// --- mus_play_music ---
extern "C" void MUS_PlayMusic() {
    if (gAudioMusicPlaybackEnabled != 0)
        MUS_SetMusicPlaying(1);
}

// --- mus_queue_play ---
extern "C" {
extern int gAudioCurrentMusicTrack;
}
extern "C" int MUS_QueuePlay(int musicId) {
    if (auto *backend = gex::active_sound_engine()) {
        if (gAudioMusicPlaybackEnabled)
            backend->queue_music(musicId);
        return 1;
    }
    if (gAudioMusicPlaybackEnabled != 0)
        gAudioCurrentMusicTrack = musicId;
    return 1;
}

// --- mus_set_music_playing ---
extern "C" {
int gAudioCurrentMusicTrack;
extern const int gMusicLoopOffsets[][2];

extern const char kStrAudioRuntimeUnknownSoundNumUsed[];
}

extern "C" void MUS_SetMusicPlaying(int isPlaying) {
    if (auto *backend = gex::active_sound_engine()) {
        if (isPlaying)
            backend->play_music();
        else
            backend->play_music_once();
        return;
    }
    const gex::AudioStreamGuard lock;
    int currentMusicId = gAudioCurrentMusicTrack;
    auto dbg = gex_cdio_debug;
    int index = 0;

    for (;;) {
        int tableMusicId = gMusicLoopOffsets[index][0];
        if (currentMusicId == tableMusicId) {
            break;
        }
        if (tableMusicId == 0) {
            dbg(kStrAudioRuntimeUnknownSoundNumUsed);
            std::exit(0);
        }
        ++index;
    }

    gMusicLoopOffset = gMusicLoopOffsets[index][1];
    if (isPlaying == 0) {
        gMusicLoopOffset = -1;
    }
    music_stream_buffer_half_state = currentMusicId;
}

// --- mus_stop ---
extern "C" void MUS_Stop() {
    if (auto *backend = gex::active_sound_engine()) {
        if (gAudioMusicPlaybackEnabled)
            backend->stop_music();
        return;
    }
    const gex::AudioStreamGuard lock;
    if (gAudioMusicPlaybackEnabled != 0)
        music_stream_buffer_half_state = -1;
}

// --- mus_stop_music ---
extern "C" void MUS_StopMusic() {
    if (gAudioMusicPlaybackEnabled != 0)
        MUS_SetMusicPlaying(0);
}
