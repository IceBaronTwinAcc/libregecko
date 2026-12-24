#include "gex/engine/music_stream.h"
#include "gex/engine/sound_worker.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
extern "C" {

extern const char kStrAudioRuntimeDirectSoundReadFileFailed[];
void music_refill_stream_buffer(void) {
    uint32_t bytesToRead, bytesRead;
    int remaining;
    void *file;
    if ((file = gMusicStreamFileHandle) != 0 && (unsigned)gMusicStreamReadOffset < 0xe000) {
        // The worker owns the file and input ring; snapshot only the shared loop request.
        int32_t loopOffset;
        {
            const gex::AudioStreamGuard lock;
            loopOffset = gMusicLoopOffset;
        }
        remaining = 0x2000;
        for (;;) {
            if (remaining + gMusicStreamWriteOffset < 0x10000)
                bytesToRead = remaining;
            else
                bytesToRead = 0x10000 - gMusicStreamWriteOffset;
            if (gex_cdio_read(gMusicStreamFileHandle, gMusicStreamInputBuffer + gMusicStreamWriteOffset, bytesToRead,
                              &bytesRead) == 0)
                break;
            if (bytesRead != bytesToRead) {
                if (loopOffset == -1) {
                    gex_cdio_close(gMusicStreamFileHandle);
                    gMusicStreamFileHandle = 0;
                    remaining = bytesRead;
                } else if (!gex_cdio_seek(gMusicStreamFileHandle, loopOffset, AssetOrigin::Begin))
                    break;
            }
            remaining -= bytesRead;
            gMusicStreamWriteOffset += bytesRead;
            gMusicStreamReadOffset += bytesRead;
            if (gMusicStreamWriteOffset == 0x10000)
                gMusicStreamWriteOffset = 0;
            if (!remaining)
                return;
        }
        gex_cdio_debug(kStrAudioRuntimeDirectSoundReadFileFailed);
        gex_cdio_close(gMusicStreamFileHandle);
        gMusicStreamFileHandle = 0;
    }
}
}
