#include "gex/engine/audio_api.h"
#include "gex/platform/audio.h"
#include <cstring>
extern "C" {
void music_clear_playback_buffer(uint32_t offset, uint32_t bytes);
int music_create_playback_buffer(void) {
    if (audio_create(gAudioDevice, 0x5622, 0x5622, &music_stream_audio_buffer) == 0) {
        // Prime the new playback buffer before the audio device can consume it.
        music_clear_playback_buffer(0, 0x5622);
        return 1;
    }
    music_stream_audio_buffer = 0;
    return 0;
}
}
