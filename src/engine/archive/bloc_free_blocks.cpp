#include "gex/engine/archive_api.h"
#include "gex/engine/block_requests.h"
extern "C" {

void BLOC_FreeBlocks(unsigned char **levelDataArray) {
    if (levelDataArray == 0)
        return;
    if (gex::is_mapped_sector_table(levelDataArray)) {
        gex::release_sector_table(levelDataArray);
        return;
    }
    auto *sector = levelDataArray;
    while (*sector != 0) {
        *(gFreeBlockTable + gNumFreeDRAMBlocks) = *sector++;
        gNumFreeDRAMBlocks = gNumFreeDRAMBlocks + 1;
        if (gDRAMBlockSize / 8192 - gNumFreeDRAMBlocks == -1) {
            gNumFreeDRAMBlocks = 0;
        }
        nblocksFree = nblocksFree + 1;
    }
    gex::release_sector_table(levelDataArray);
}
}
