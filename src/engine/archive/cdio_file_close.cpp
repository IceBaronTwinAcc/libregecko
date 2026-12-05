#include "gex/engine/archive_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"

void CDIO_FileClose(void *fileHandle) {
    void **handleEntry = gArchiveFileHandles;
    int handleIndex = 0;
    do {
        if (*handleEntry == fileHandle) {
            gex_cdio_close(fileHandle);
            --nFileHandles;
            gArchiveFileHandles[handleIndex] = 0;
            return;
        }
        handleEntry = handleEntry + 1;
        handleIndex = handleIndex + 1;
    } while (handleEntry < gArchiveFileHandles + 8);
    gex_cdio_debug(kStrArchiveRuntimeCDIOUnknownFileHandleUsedFileClose);
}
