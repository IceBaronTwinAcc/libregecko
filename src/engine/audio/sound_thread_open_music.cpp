#include "gex/engine/audio_api.h"
#include "gex/engine/music_stream.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/audio.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include <cstring>
extern "C" {

int music_create_playback_buffer(void);

extern const char kStrAudioRuntimeMUSGex3MUS[];
extern const char kStrAudioRuntimeDirectSoundFileOpenFailed[];
extern const char kStrAudioRuntimeDirectSoundRead2Failed[];
extern const char kStrAudioRuntimeDirectSoundLock3Failed[];
}
extern "C" void SoundThreadOpenMusic(void) {
    void *firstSegment;
    uint32_t secondSegmentBytes;
    void *secondSegment;
    uint32_t firstSegmentBytes;
    uint32_t bytesRead;
    char fileName[256];
    if (music_stream_audio_buffer != 0 || music_create_playback_buffer() != 0) {
        if (gMusicStreamFileHandle != 0) {
            gex_cdio_close(gMusicStreamFileHandle);
            gMusicStreamFileHandle = 0;
        }
        audio_stop(music_stream_audio_buffer);
        audio_seek(music_stream_audio_buffer, 0);
        gex_cdio_format_path(fileName, kStrAudioRuntimeMUSGex3MUS, music_stream_buffer_half_state);
        gMusicStreamFileHandle = gex_cdio_open(fileName);
        if (!gMusicStreamFileHandle) {
            gex_cdio_format_path(fileName, kStrAudioRuntimeDirectSoundFileOpenFailed, music_stream_buffer_half_state);
            gex_cdio_debug(fileName);
            gMusicStreamFileHandle = 0;
            return;
        }
        if (gex_cdio_read(gMusicStreamFileHandle, gMusicStreamInputBuffer, 0xe000, &bytesRead) == 0) {
            gex_cdio_debug(kStrAudioRuntimeDirectSoundRead2Failed);
            gex_cdio_close(gMusicStreamFileHandle);
            gMusicStreamFileHandle = 0;
            return;
        }
        if (audio_map(music_stream_audio_buffer, 0, 0x2b11, &firstSegment, &firstSegmentBytes, &secondSegment,
                      &secondSegmentBytes) != 0) {
            gex_cdio_debug(kStrAudioRuntimeDirectSoundLock3Failed);
            gex_cdio_close(gMusicStreamFileHandle);
            gMusicStreamFileHandle = 0;
            return;
        }
        memcpy(firstSegment, gMusicStreamInputBuffer, 0x2b11);
        audio_unmap(music_stream_audio_buffer, firstSegment, firstSegmentBytes, secondSegment, secondSegmentBytes);
        gMusicStreamWriteOffset = 0xe000;
        gMusicPlaybackOffset = 0x2b11;
        gMusicWorkerStopRequested = 1;
        gMusicStreamDrainPending = 0;
        gMusicStreamReadOffset = 0xb4ef;
        audio_volume(music_stream_audio_buffer, gMusicAppliedVolume);
        audio_play(music_stream_audio_buffer, true);
    }
}
