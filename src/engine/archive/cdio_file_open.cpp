#include "gex/engine/archive_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
extern "C" {

void __debugbreak(void);
void WinShowError(int, const char *, ...);

void *CDIO_FileOpen(const char *filename) {
    void *file;
    do {
        file = gex_cdio_open(filename);
        if (!file)
            WinShowError(1, gArchiveFileAccessErrorMessage);
    } while (!file);
    ++nFileHandles;
    int index = 0;
    while (gArchiveFileHandles[index] != 0)
        ++index;
    gArchiveFileHandles[index] = file;
    return file;
}
}