#include "gex/engine/archive_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/archive_file.h"
#include <cstring>
extern "C" {
int FILE_Open(void *parent, void *member, int index) {
    auto *directory = static_cast<gex::ArchiveDirectory *>(parent);
    auto *file = static_cast<gex::ArchiveFile *>(member);
    char levelFilename[256];
    *file = {};
    file->directory = directory;
    if (directory->mode != gex::ArchiveMode::LooseFiles) {
        const auto *entry = static_cast<const unsigned char *>(directory->entries) + index * gex::archive_entry_bytes;
        file->size = gex::archive_word(entry + 4);
        file->offset = gex::archive_word(entry + 8);
        file->handle = directory->handle;
    } else {
        gex_cdio_format_path(levelFilename, kStrArchiveRuntimeLEVGex3LEV, index);
        file->handle = CDIO_FileOpen(levelFilename);
        file->size = CDIO_FileSize(file->handle);
    }
    return 1;
}
}
