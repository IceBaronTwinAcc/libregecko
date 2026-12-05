#include "gex/engine/archive_api.h"
#include "gex/engine/archive_file.h"

// --- async_done_loading ---
extern "C" {
extern "C" int ASYNC_DoneLoading(gex::ArchiveReadRequest *request) {
    using State = gex::ArchiveReadRequest::State;
    if (request->state != State::Pending) {
        if (request->state == State::Ready) {
            FILE_Close(&request->file);
            request->state = State::Closed;
        }
        return 1;
    }
    return 0;
}
}

// --- async_load_file_to_mem ---
extern "C" {
extern const char kStrLevelRuntimeAttemptLoadBytesAreaBytes[];
void assert_fail(const char *, ...);
int FILE_Open(void *, void *, int);
void ASYNC_LoadFileToMem(void *directory, int fileIndex, gex::ArchiveReadRequest *request, void *outputBuffer,
                         int bytesToRead) {
    request->state = gex::ArchiveReadRequest::State::Pending;
    auto *fileEntry = &request->file;
    int readByteCount;
    FILE_Open(directory, fileEntry, fileIndex);
    readByteCount = (fileEntry->size + 0x7ff) / 0x800 * 0x800;
    if (bytesToRead < readByteCount) {
        assert_fail(kStrLevelRuntimeAttemptLoadBytesAreaBytes, readByteCount, bytesToRead);
        readByteCount = bytesToRead;
    }
    // CDIO reads synchronously; polling still owns the file close.
    FILE_ReadMaybeFromIDL(fileEntry, outputBuffer, readByteCount);
    request->state = gex::ArchiveReadRequest::State::Ready;
}
}
