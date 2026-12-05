#include "gex/engine/archive_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/archive_file.h"
#include <cstring>
using GexLevFileStruct = gex::ArchiveDirectory;
extern "C" {
int CDIO_ReadFileTables(GexLevFileStruct *file);
int CDIO_OpenDirectory(void *idl, GexLevFileStruct *file, int levelNumber) {
    char name[256];
    *file = {};
    if (levelNumber != 13) {
        file->mode = gex::ArchiveMode::PackedFile;
        gex_cdio_format_path(name, kStrArchiveRuntimeLEVGex3LEV, levelNumber);
        file->handle = CDIO_FileOpen(name);
        CDIO_ReadFileTables(file);
    } else {
        file->count = gex::archive_word(gIDL);
        file->entries = gIDL + 4;
        file->mode = gex::ArchiveMode::MemoryImage;
    }
    return 1;
}
}
