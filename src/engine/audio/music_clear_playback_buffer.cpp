#include "gex/engine/audio_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/audio.h"
#include <cstdint>
#include <cstring>

extern "C" const char kStrAudioRuntimeDirectSoundLock2Failed[];

extern "C" void music_clear_playback_buffer(uint32_t bufferOffset, uint32_t byteCount) {
    int lockResult;
    void **firstSegmentOut;
    uint32_t *firstSegmentBytesOut;
    void **secondSegmentOut;
    uint32_t *secondSegmentBytesOut;
    void *firstSegment;
    uint32_t secondSegmentBytes;
    void *secondSegment;
    uint32_t firstSegmentBytes;

    secondSegmentBytesOut = &secondSegmentBytes;
    secondSegmentOut = &secondSegment;
    firstSegmentBytesOut = &firstSegmentBytes;
    firstSegmentOut = &firstSegment;
    lockResult = audio_map(music_stream_audio_buffer, bufferOffset, byteCount, firstSegmentOut, firstSegmentBytesOut,
                           secondSegmentOut, secondSegmentBytesOut);
    if (lockResult == 0) {
        std::memset(firstSegment, 0x80, firstSegmentBytes);
        if (secondSegmentBytes)
            std::memset(secondSegment, 0x80, secondSegmentBytes);
        audio_unmap(music_stream_audio_buffer, firstSegment, firstSegmentBytes, secondSegment, secondSegmentBytes);
        return;
    }
    gex_cdio_debug(kStrAudioRuntimeDirectSoundLock2Failed);
}