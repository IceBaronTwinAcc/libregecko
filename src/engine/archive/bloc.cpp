#include "gex/engine/archive_api.h"
#include "gex/engine/block_requests.h"
#include "gex/platform/fs.h"
#include "gex/engine/debug.h"

extern "C" int FILE_Open(void *, void *, int);
extern "C" void gex_exit(int);

// --- bloc_close_block_support ---
extern "C" void BLOC_CloseBlockSupport(void) {
    gex::close_sector_tables();
    free_memory(gDRAMBlocks);
    free_memory(gVRAMBlocks);
    free_memory(gFreeBlockTable);
}

// --- bloc_load_blocks ---
extern "C" {

void BLOC_BlockLoader();

void BLOC_LoadBlocks(gex::ArchiveDirectory *levelFileHandle, int requestedLevelNumber, unsigned char ***nextTilePtr,
                     unsigned char **currentTilePtr) {
    *nextTilePtr = nullptr;
    *currentTilePtr = nullptr;
    auto *request = gArchiveBlockLoadRequests + gNextReadRequestIndex;
    request->table_output = nextTilePtr;
    request->root_output = currentTilePtr;
    request->levelNumber = requestedLevelNumber;
    request->directory = levelFileHandle;
    request->sectors = nullptr;
    request->initialized = 0;
    gNextReadRequestIndex++;
    if (gNextReadRequestIndex == 10)
        gNextReadRequestIndex = 0;
    gNumReadRequests++;
    BLOC_BlockLoader();
}
}

// --- bloc_open_block_support ---
extern "C" void BLOC_LoadReadOnlyBlocks(gex::ArchiveDirectory *directory, int resource, unsigned char ***table,
                                        unsigned char **root) {
    *table = nullptr;
    *root = nullptr;
    if (gex::detail::asset_mapper_slot()) {
        gex::ArchiveFile file{};
        FILE_Open(directory, &file, resource);
        const auto view = gex::map_asset_memory(file.handle);
        if (view.data && file.offset <= view.size && file.size <= view.size - file.offset) {
            const auto count = (uint64_t{file.size} + gex::retail_block_bytes - 1) / gex::retail_block_bytes;
            *table = gex::map_sector_table(view.data + file.offset, file.size);
            FILE_Close(&file);
            if (!*table) {
                assert_fail("Could not map read-only archive resource %d", resource);
                gex_exit(10);
                return;
            }
            *root = (*table)[0] + (count + 1) * gex::retail_block_word_bytes;
            return;
        }
        FILE_Close(&file);
    }
    BLOC_LoadBlocks(directory, resource, table, root);
}

extern "C" {

void *MEM_AllocMem(int size);
unsigned char **BLOC_InitTable(unsigned char **table, void *blocks, int count);

void BLOC_OpenBlockSupport(void) {
    unsigned char **next;
    unsigned char **table;
    gNextReadRequestIndex = 0;
    gArchiveLevelFileFieldOne = 0;
    gArchiveCurrentBlockIndex = 0;
    gNumReadRequests = 0;
    gArchiveCurrentBlockNumber = 0;
    gArchiveLevelFileFieldFour = 0;
    gArchiveLevelFileFieldFive = 0;
    gArchiveLoadedBlockCount = 0;
    gNumFreeDRAMBlocks = gDRAMBlockSize / 8192;
    nblocksFree = gNumFreeDRAMBlocks;
    gFreeBlockTable = (unsigned char **)MEM_AllocMem((gNumFreeDRAMBlocks + 1) * sizeof(*gFreeBlockTable));
    gVRAMBlocks = MEM_AllocMem((gVRAMBlockSize / 8192) * 8192);
    gDRAMBlocks = MEM_AllocMem((gDRAMBlockSize / 8192 - gVRAMBlockSize / 8192) * 8192);
    table = gFreeBlockTable;
    next = BLOC_InitTable(table, gVRAMBlocks, gVRAMBlockSize / 8192);
    BLOC_InitTable(next, gDRAMBlocks, gDRAMBlockSize / 8192 - gVRAMBlockSize / 8192);
    if (gHasBlocks == 0)
        gHasBlocks = 1;
}
}

// --- bloc_wait_for_blocks_to_load ---
extern "C" {
extern "C" void BLOC_WaitForBlocksToLoad() {}
}
