#pragma once

#include <stdint.h>

namespace gex {
enum class ArchiveMode { Closed, LooseFiles, PackedFile, MemoryImage };

struct ArchiveDirectory {
    int32_t count;
    const void *entries;
    void *handle;
    ArchiveMode mode;
};

struct ArchiveFile {
    uint32_t size;
    ArchiveDirectory *directory;
    void *handle;
    uint32_t offset;
};

struct ArchiveReadRequest {
    enum class State { Pending, Ready, Closed };
    ArchiveFile file{};
    State state = State::Pending;
};

constexpr unsigned archive_entry_bytes = 16;

inline uint16_t archive_half(const unsigned char *bytes) {
    return uint16_t{bytes[0]} | (uint16_t{bytes[1]} << 8);
}

inline uint32_t archive_word(const unsigned char *bytes) {
    return uint32_t{bytes[0]} | (uint32_t{bytes[1]} << 8) | (uint32_t{bytes[2]} << 16) | (uint32_t{bytes[3]} << 24);
}

inline void write_archive_half(unsigned char *bytes, uint16_t value) {
    bytes[0] = static_cast<unsigned char>(value);
    bytes[1] = static_cast<unsigned char>(value >> 8);
}

inline void write_archive_word(unsigned char *bytes, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        bytes[i] = static_cast<unsigned char>(value >> (i * 8));
}
} // namespace gex

extern "C" {
void *CDIO_FileOpen(const char *);
void CDIO_FileClose(void *);
void CDIO_FileRead(void *, void *, uint32_t);
uint32_t CDIO_FileSize(void *);
void CDIO_FileSeek(void *, int64_t, uint32_t);
int CDIO_OpenDirectory(void *, gex::ArchiveDirectory *, int);
int CDIO_CloseDirectory(gex::ArchiveDirectory *);
extern gex::ArchiveDirectory *gArchiveIdlDirectory, *gLevelDir, *gIDLDir;
void ASYNC_LoadFileToMem(void *, int, gex::ArchiveReadRequest *, void *, int);
int ASYNC_DoneLoading(gex::ArchiveReadRequest *);
extern gex::ArchiveReadRequest *gLevelDemoSequenceReadRequest;
}
