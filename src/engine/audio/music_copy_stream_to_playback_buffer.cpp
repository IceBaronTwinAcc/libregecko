#include "gex/engine/audio_api.h"
#include "gex/engine/music_stream.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/audio.h"
#include <cstring>
extern "C" {
extern char kStrAudioRuntimeDirectSoundLockFailed[];
void music_copy_stream_to_playback_buffer(int bufferHalf) {
    unsigned int chunk;
    void *ptr1;
    void *ptr2;
    uint32_t bytes1;
    unsigned char *source;
    unsigned int left;
    unsigned char *dest;
    int32_t result;
    uint32_t bytes2;
    if (bufferHalf)
        result = audio_map(music_stream_audio_buffer, 0x2b11, 0x2b11, &ptr1, &bytes1, &ptr2, &bytes2);
    else
        result = audio_map(music_stream_audio_buffer, 0, 0x2b11, &ptr1, &bytes1, &ptr2, &bytes2);
    if (!result) {
        dest = (unsigned char *)ptr1;
        left = 0x2b11;
        do {
            chunk = left;
            if (gMusicStreamReadOffset) {
                source = gMusicStreamInputBuffer + gMusicPlaybackOffset;
                if (left > gMusicStreamReadOffset)
                    chunk = gMusicStreamReadOffset;
                if (gMusicPlaybackOffset + chunk >= 0x10000) {
                    chunk = 0x10000 - gMusicPlaybackOffset;
                    gMusicPlaybackOffset = 0;
                } else
                    gMusicPlaybackOffset += chunk;
                gMusicStreamReadOffset -= chunk;
                memcpy(dest, source, chunk);
            } else
                std::memset(dest, 0x80, left);
            dest += chunk;
            left -= (unsigned)chunk;
        } while (left);
        audio_unmap(music_stream_audio_buffer, ptr1, bytes1, ptr2, bytes2);
    } else
        gex_cdio_debug(kStrAudioRuntimeDirectSoundLockFailed);
}
}
