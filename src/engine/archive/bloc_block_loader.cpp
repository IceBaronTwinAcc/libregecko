#include "gex/engine/archive_api.h"
#include "gex/engine/debug.h"
#include "gex/engine/block_requests.h"

extern "C" {

void FILE_Close(void *);
int FILE_Open(void *, void *, int);
void gex_exit(int);

void assert_fail(const char *, ...);
int FILE_ReadMaybeFromIDL(void *, void *, uint32_t);

void BLOC_BlockLoader(void) {
    int blocksToSchedule;
    gex::BlockLoadRequest *request;
    int blocksToRead;
    unsigned char *blockData;
    gex::BlockSectorRead *readRequest;
    while (gArchiveCurrentBlockIndex != gArchiveLevelFileFieldOne) {
        request = &gArchiveBlockLoadRequests[gArchiveLevelFileFieldOne];
        if (request->loaded != request->total)
            break;
        FILE_Close(&request->file);
        if (++gArchiveLevelFileFieldOne == 10)
            gArchiveLevelFileFieldOne = 0;
        gNumReadRequests--;
    }
    blocksToSchedule = 8 - gArchiveLevelFileFieldFive < nblocksFree ? 8 - gArchiveLevelFileFieldFive : nblocksFree;
    while (blocksToSchedule) {
        if (gArchiveCurrentBlockIndex != gNextReadRequestIndex) {
            request = &gArchiveBlockLoadRequests[gArchiveCurrentBlockIndex];
            if (!request->initialized) {
                request->initialized = 1;
                FILE_Open(request->directory, &request->file, request->levelNumber);
                request->total = request->remaining = static_cast<int>(
                    (static_cast<uint64_t>(static_cast<uint32_t>(request->file.size)) + 0x1fffu) >> 13);
                request->loaded = 0;
                if (nblocksFree < request->total) {
                    assert_fail(kStrArchiveRuntimeNotEnoughBlocks, nblocksFree, request->total);
                    gex_exit(10);
                }
                if (request->total) {
                    request->sectors = gex::allocate_sector_table(request->total);
                    if (!request->sectors) {
                        assert_fail("Could not allocate sector table for %d blocks", request->total);
                        gex_exit(10);
                        return;
                    }
                }
            }
            blocksToRead = request->remaining;
            if (blocksToRead) {
                blocksToSchedule -= blocksToRead;
                do {
                    blockData = gFreeBlockTable[gArchiveLoadedBlockCount];
                    TracePrintf_Debug(kStrArchiveRuntimeSchedulingBlock, gArchiveCurrentBlockNumber, blockData);
                    readRequest = &READ_REQUEST_2_ARRAY[gArchiveCurrentBlockNumber];
                    readRequest->data = blockData;
                    readRequest->index = request->total - request->remaining;
                    readRequest->busy = 1;
                    readRequest->list = request;
                    TracePrintf_Debug(kStrArchiveRuntimeReadingBlock, blockData, gArchiveLoadedBlockCount);
                    request->remaining--;
                    if (++gArchiveCurrentBlockNumber == 9)
                        gArchiveCurrentBlockNumber = 0;
                    gArchiveLevelFileFieldFive++;
                    if (gDRAMBlockSize / 0x2000 - ++gArchiveLoadedBlockCount == -1)
                        gArchiveLoadedBlockCount = 0;
                    nblocksFree--;
                    FILE_ReadMaybeFromIDL(&request->file, blockData, gex::retail_block_bytes);
                    BLOC_Loaded(readRequest);
                } while (--blocksToRead);
                if (request->remaining)
                    continue;
            }
            if (++gArchiveCurrentBlockIndex == 10)
                gArchiveCurrentBlockIndex = 0;
        } else
            blocksToSchedule = 0;
    }
}
}
