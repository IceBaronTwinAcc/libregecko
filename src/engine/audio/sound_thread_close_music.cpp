#include "gex/engine/audio_api.h"
#include "gex/engine/music_stream.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/audio.h"
extern "C" {

extern char kStrAudioRuntimeDirectSoundGetCurrentPositionFailed[];
void music_copy_stream_to_playback_buffer(int half);
void SoundThreadCloseMusic(void) {
    uint32_t play;
    uint32_t write;
    int crossedBufferHalf;
    if (!music_stream_audio_buffer)
        return;
    if (!audio_position(music_stream_audio_buffer, &play, &write)) {
        crossedBufferHalf = 0;
        if (gMusicWorkerStopRequested) {
            if (play < 0x2b11)
                crossedBufferHalf = 1;
        } else if (play >= 0x2b11)
            crossedBufferHalf = 1;
        if (crossedBufferHalf) {
            if (!gMusicStreamReadOffset && !gMusicStreamFileHandle) {
                if (gMusicStreamDrainPending) {
                    gMusicStreamDrainPending = 0;
                    audio_release(music_stream_audio_buffer);
                    music_stream_audio_buffer = 0;
                    return;
                }
                // Let the final half-buffer finish playing while filling the other half with silence.
                gMusicStreamDrainPending = 1;
            }
            music_copy_stream_to_playback_buffer(gMusicWorkerStopRequested);
            gMusicWorkerStopRequested ^= 1;
        }
    } else {
        gex_cdio_debug(kStrAudioRuntimeDirectSoundGetCurrentPositionFailed);
    }
}
}