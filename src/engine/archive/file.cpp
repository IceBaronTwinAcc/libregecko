#include "gex/engine/archive_api.h"
#include "gex/engine/archive_file.h"

namespace {
struct AsyncReadOwner {
    int completed;
};

struct AsyncReadCallbackRequest {
    AsyncReadOwner *owner;
};

struct FileReadRequest {
    void *header[2];
    AsyncReadCallbackRequest callbackRequest;
    int completionState;
};
} // namespace

// --- file_close ---
extern "C" {

extern "C" void FILE_Close(void *fileHandle) {
    auto &file = *static_cast<gex::ArchiveFile *>(fileHandle);
    if (file.directory->mode == gex::ArchiveMode::LooseFiles)
        CDIO_FileClose(file.handle);
    file = {};
}
}

// --- file_mark_async_read_owner_complete ---
// The async read callback at 00437f00 marks its request owner complete.
// inventory entry for this address.
extern "C" void file_mark_async_read_owner_complete(void *request) {
    auto *callbackRequest = static_cast<AsyncReadCallbackRequest *>(request);
    callbackRequest->owner->completed = 1;
}

// --- file_read_with_completion_callback ---
extern "C" {
extern "C" int file_read_with_completion_callback(void *file, void *request, void *outputBuffer, unsigned int byteCount,
                                                  void (*completionCallback)(void *)) {
    auto *readRequest = static_cast<FileReadRequest *>(request);
    readRequest->completionState = 0;
    FILE_ReadMaybeFromIDL(file, outputBuffer, byteCount);
    if (completionCallback != 0)
        completionCallback(&readRequest->callbackRequest);
    return 1;
}
}
