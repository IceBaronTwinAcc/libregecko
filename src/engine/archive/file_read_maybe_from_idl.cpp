#include "gex/engine/archive_api.h"
#include "gex/engine/archive_file.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include <cstring>
#include <cinttypes>

extern "C" {
void assert_fail(const char *, ...);
}

extern "C" int FILE_ReadMaybeFromIDL(void *member, void *buffer, uint32_t bytes) {
    auto *file = static_cast<gex::ArchiveFile *>(member);
    const uint64_t next = uint64_t{file->offset} + bytes;
    if (next > UINT32_MAX) {
        assert_fail("Archive cursor overflow: offset %" PRIu32 ", bytes %" PRIu32, file->offset, bytes);
        gex_debug_break();
        return 0;
    }
    if (!bytes)
        return 1;
    if (file->directory->mode == gex::ArchiveMode::MemoryImage)
        std::memcpy(buffer, gIDL + file->offset, bytes);
    else {
        CDIO_FileSeek(file->handle, file->offset, 0);
        CDIO_FileRead(file->handle, buffer, bytes);
    }
    file->offset = static_cast<uint32_t>(next);
    return 1;
}
