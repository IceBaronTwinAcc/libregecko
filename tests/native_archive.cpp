#include "gex/engine/archive_file.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"

#include <cstdio>
#include <cstring>

extern "C" {
int FILE_Open(void *, void *, int);
int FILE_ReadMaybeFromIDL(void *, void *, uint32_t);
const unsigned char *gIDL = nullptr;
char kStrArchiveRuntimeLEVGex3LEV[] = "LEV\\GEX%3d.LEV";
}

namespace {
struct InvalidRead {};
int handle_token;
int seeks, reads;
int64_t seek_distance;
uint32_t seek_origin, read_bytes;
void *read_handle;
} // namespace

int gex_cdio_format_path(char *output, const char *, ...) {
    std::strcpy(output, "fixture.lev");
    return 11;
}

void gex_debug_break() {
    throw InvalidRead{};
}
extern "C" void assert_fail(const char *, ...) {
    throw InvalidRead{};
}
extern "C" void *CDIO_FileOpen(const char *) {
    return &handle_token;
}
extern "C" uint32_t CDIO_FileSize(void *) {
    return 0x80000020u;
}
extern "C" void CDIO_FileSeek(void *handle, int64_t distance, uint32_t origin) {
    ++seeks;
    read_handle = handle;
    seek_distance = distance;
    seek_origin = origin;
}
extern "C" void CDIO_FileRead(void *handle, void *output, uint32_t bytes) {
    ++reads;
    read_handle = handle;
    read_bytes = bytes;
    std::memset(output, 0x5a, bytes);
}

int main() {
    unsigned char entries[33]{};
    auto *first = entries + 1;
    gex::write_archive_word(first + 4, 0x80000020u);
    gex::write_archive_word(first + 8, 3);
    gex::write_archive_word(first + 16 + 4, 5);
    gex::write_archive_word(first + 16 + 8, 0x80000003u);
    gex::ArchiveDirectory directory{2, first, &handle_token, gex::ArchiveMode::PackedFile};
    gex::ArchiveFile file{};
    bool good =
        FILE_Open(&directory, &file, 0) && file.size == 0x80000020u && file.offset == 3 && file.handle == &handle_token;
    good &= FILE_Open(&directory, &file, 1) && file.size == 5 && file.offset == 0x80000003u;
    unsigned char output[5]{};
    good &= FILE_ReadMaybeFromIDL(&file, output, sizeof(output)) && seeks == 1 && reads == 1 &&
            seek_distance == INT64_C(0x80000003) && seek_origin == 0 && read_handle == &handle_token &&
            read_bytes == sizeof(output) && file.offset == 0x80000008u && output[0] == 0x5a && output[4] == 0x5a;

    file.offset = UINT32_MAX - 1;
    try {
        FILE_ReadMaybeFromIDL(&file, output, sizeof(output));
        good = false;
    } catch (const InvalidRead &) {
        good &= seeks == 1 && reads == 1 && file.offset == UINT32_MAX - 1;
    }
    directory.mode = gex::ArchiveMode::MemoryImage;
    unsigned char image[9]{0, 3, 7, 11, 13, 17, 19, 23, 29};
    gIDL = image + 1;
    file.offset = 1;
    good &= FILE_ReadMaybeFromIDL(&file, output, sizeof(output)) && file.offset == 6 && output[0] == 7 &&
            output[4] == 19 && seeks == 1 && reads == 1;
    gIDL = nullptr;
    file.offset = UINT32_MAX;
    good &= FILE_ReadMaybeFromIDL(&file, nullptr, 0) && file.offset == UINT32_MAX && seeks == 1 && reads == 1;

    directory.mode = gex::ArchiveMode::LooseFiles;
    good &=
        FILE_Open(&directory, &file, 0) && file.size == 0x80000020u && file.offset == 0 && file.handle == &handle_token;
    if (!good)
        std::fputs("Native archive metadata/cursor regression\n", stderr);
    return good ? 0 : 1;
}
