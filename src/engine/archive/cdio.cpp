#include "gex/engine/archive_api.h"
#include "gex/engine/archive_file.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include <cstring>
#include "gex/game/core_api.h"

// --- cdio_close_directory ---
using Directory = gex::ArchiveDirectory;
extern "C" {
int CDIO_CloseDirectory(Directory *dir) {
    if (dir->mode == gex::ArchiveMode::PackedFile) {
        CDIO_FileClose(dir->handle);
        free_memory(const_cast<void *>(dir->entries));
    }
    *dir = {};
    return 0;
}
}

// --- cdio_close_file_system ---
extern "C" {

extern char kStrArchiveStartupAssetsCDIOHaveDOpenFilesOnClos[];
void assert_fail(const char *fmt, ...);
void free_memory(void *block);

void CDIO_CloseFileSystem(void) {
    void **handle;
    if (nFileHandles) {
        assert_fail(kStrArchiveStartupAssetsCDIOHaveDOpenFilesOnClos, nFileHandles);
        for (handle = gArchiveFileHandles; handle < &gArchiveFileHandles[8]; handle++) {
            if (*handle) {
                gex_cdio_close(*handle);
                *handle = 0;
            }
        }
        nFileHandles = 0;
    }
    idl_close_archive_file();
}
}

// --- cdio_file_read ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void CDIO_FileRead(void *file, void *buffer, uint32_t size) {
    uint32_t read;
    // The error dialog allows a retry after the disc becomes readable again.
    while (!gex_cdio_read(file, buffer, size, &read))
        WinShowError(1, gArchiveFileAccessErrorMessage);
}
}

// --- cdio_file_size ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

uint32_t CDIO_FileSize(void *file) {
    uint32_t size;
    while (!gex_cdio_size(file, &size))
        WinShowError(1, gArchiveFileAccessErrorMessage);
    return size;
}
}

// --- cdio_read_file_tables ---
using FileTables = gex::ArchiveDirectory;
extern "C" {

int CDIO_ReadFileTables(FileTables *tables) {
    int tableSize;
    unsigned char count[4]{};
    CDIO_FileRead(tables->handle, count, sizeof(count));
    gArchiveCurrentFileSize = gex::archive_word(count);
    tableSize = (gArchiveCurrentFileSize + 1) * gex::archive_entry_bytes;
    tables->count = gArchiveCurrentFileSize;
    auto *entries = MEM_AllocMem(tableSize);
    CDIO_FileRead(tables->handle, entries, tableSize);
    tables->entries = entries;
    return 1;
}
}
