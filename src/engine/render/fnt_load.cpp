#include "gex/engine/archive_api.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/render_api.h"
extern "C" {
int FILE_Open(void *, void *, int);
void *MEM_AllocMem(int);

void *FNT_Load(void *idlFileHandle, int levelIndex) {
    gex::ArchiveFile fileHandle;
    int fileSize;
    void *outputBuffer;

    FILE_Open(idlFileHandle, &fileHandle, levelIndex);
    fileSize = fileHandle.size;
    outputBuffer = MEM_AllocMem(fileSize);
    FILE_ReadMaybeFromIDL(&fileHandle, outputBuffer, fileSize);
    FILE_Close(&fileHandle);
    return outputBuffer;
}
}