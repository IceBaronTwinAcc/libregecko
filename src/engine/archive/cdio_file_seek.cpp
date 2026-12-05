#include "gex/engine/archive_api.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
// CDIO seek repeats after the game's file-access error prompt.

extern "C" {

void WinShowError(int, const char *, ...);
}

extern "C" void CDIO_FileSeek(void *file, int64_t distance, uint32_t origin) {
    while (!gex_cdio_seek(file, distance, static_cast<AssetOrigin>(origin)))
        WinShowError(1, gArchiveFileAccessErrorMessage);
}
