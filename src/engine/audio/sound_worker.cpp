#include "gex/engine/audio_api.h"
#include "gex/platform/audio.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/sound_worker.h"

extern "C" {

void SoundThread();
}

namespace {
bool sound_worker_enabled = true;

void run_initialized_sound_worker() {
    SoundThread();
}
} // namespace

void gex::set_sound_worker_enabled(bool enabled) {
    sound_worker_enabled = enabled;
}

void gex::start_sound_worker() {
    if (active_sound_engine())
        return;
    const AudioStreamGuard lock;
    if (!sound_worker_enabled || !gAudioDevice) {
        gAudioWorkerStopRequested = 1;
        return;
    }
    gAudioWorkerStopRequested = 0;
    gMusicPlaybackPaused = 0;
    gMusicStreamReady = 1;
    if (!gex_start_audio_thread(run_initialized_sound_worker)) {
        gAudioWorkerStopRequested = 1;
        gMusicStreamReady = 0;
        gex_cdio_debug("GEX sound worker could not start\n");
    }
}

void gex::stop_sound_worker() {
    if (active_sound_engine())
        return;
    {
        const AudioStreamGuard lock;
        gAudioWorkerStopRequested = 1;
        gex_notify_audio_stream();
    }
    gex_join_audio_thread();
}
