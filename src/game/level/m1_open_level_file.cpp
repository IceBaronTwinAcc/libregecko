#include "gex/engine/debug.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/archive_api.h"
extern "C" {
extern "C" int FILE_Open(void *, void *, int);

extern "C" {
extern const char kStrLevelRuntimeNoFileThisLevel[];
}

extern "C" int M1_OpenLevelFile(gex::ArchiveDirectory *levelFileHandle, int sectionType, unsigned char ***levelDataPtr,
                                unsigned char **outputDataPtr) {
    gex::ArchiveFile file{};

    FILE_Open(levelFileHandle, &file, sectionType);
    const auto size = file.size;
    FILE_Close(&file);
    if (size < 0x800) {
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeNoFileThisLevel), sectionType);
        return 0;
    }
    BLOC_LoadBlocks(levelFileHandle, sectionType, levelDataPtr, outputDataPtr);
    return 1;
}
}
