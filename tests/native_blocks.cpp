#include "gex/engine/block_requests.h"
#include "native_fixture_errors.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
extern int gNextReadRequestIndex, gArchiveLevelFileFieldOne, gArchiveCurrentBlockIndex;
extern int gNumReadRequests, gArchiveCurrentBlockNumber, gArchiveLevelFileFieldFour;
extern int gArchiveLevelFileFieldFive, gArchiveLoadedBlockCount;
extern int gNumFreeDRAMBlocks, nblocksFree, gDRAMBlockSize;
extern unsigned char **gFreeBlockTable;
unsigned char **BLOC_InitTable(unsigned char **, void *, int);
void BLOC_BlockLoader();
}

namespace {
uint32_t file_size;
unsigned reads, closes;
unsigned char bytes[2 * gex::retail_block_bytes + 1];
} // namespace

extern "C" int FILE_Open(void *, void *output, int) {
    auto *file = static_cast<gex::ArchiveFile *>(output);
    *file = {};
    file->size = file_size;
    reads = 0;
    return 1;
}

extern "C" int FILE_ReadMaybeFromIDL(void *, void *output, uint32_t size) {
    if (size != gex::retail_block_bytes || reads >= 2)
        std::abort();
    std::memset(output, static_cast<int>(0x31 + reads), size);
    ++reads;
    return 1;
}

extern "C" void FILE_Close(void *) {
    ++closes;
}
extern "C" void gex_exit(int) {
    std::abort();
}

bool test_native_blocks() {
    unsigned char *free_blocks[3]{};
    bool ok = BLOC_InitTable(free_blocks, bytes + 1, 2) == free_blocks + 2 && free_blocks[0] == bytes + 1 &&
              free_blocks[1] == bytes + 1 + gex::retail_block_bytes;
    gFreeBlockTable = free_blocks;
    gDRAMBlockSize = 2 * gex::retail_block_bytes;
    const auto reset = [] {
        gNextReadRequestIndex = 1;
        gArchiveLevelFileFieldOne = gArchiveCurrentBlockIndex = 0;
        gNumReadRequests = 1;
        gArchiveCurrentBlockNumber = gArchiveLevelFileFieldFour = 0;
        gArchiveLevelFileFieldFive = gArchiveLoadedBlockCount = 0;
        gNumFreeDRAMBlocks = nblocksFree = 2;
        for (auto &request : gArchiveBlockLoadRequests)
            request = {};
        for (auto &read : READ_REQUEST_2_ARRAY)
            read = {};
    };
    reset();
    unsigned char **table = nullptr;
    unsigned char *root = nullptr;
    gex::ArchiveDirectory directory{};
    gArchiveBlockLoadRequests[0].directory = &directory;
    gArchiveBlockLoadRequests[0].table_output = &table;
    gArchiveBlockLoadRequests[0].root_output = &root;
    file_size = gex::retail_block_bytes + 1;
    closes = 0;
    BLOC_BlockLoader();
    ok &= table && table[0] == bytes + 1 && table[1] == bytes + 1 + gex::retail_block_bytes && !table[2] &&
          root == bytes + 13 && reads == 2 && !nblocksFree && !gArchiveLevelFileFieldFive &&
          gex::find_sector_table(root) == table && LINK_RESOLVE(table, 0x100003) == bytes + 3 + gex::retail_block_bytes;
    BLOC_BlockLoader();
    ok &= closes == 1 && !gNumReadRequests;
    BLOC_FreeBlocks(table);
    ok &= nblocksFree == 2 && !gex::find_sector_table(root) && free_blocks[2] == bytes + 1 &&
          free_blocks[0] == bytes + 1 + gex::retail_block_bytes;
    const uint32_t sizes[]{0x7fffffffu, 0x80000020u, UINT32_MAX - 1};
    const int counts[]{262144, 262145, 524288};
    for (unsigned i = 0; i < 3; ++i) {
        reset();
        file_size = sizes[i];
        try {
            BLOC_BlockLoader();
            ok = false;
        } catch (const InvalidCacheInput &) {
            ok &= gArchiveBlockLoadRequests[0].total == counts[i] && !reads && nblocksFree == 2;
        }
    }
    gFreeBlockTable = nullptr;
    for (auto &request : gArchiveBlockLoadRequests)
        request = {};
    if (!ok)
        std::fputs("native block scheduling, packed root, ring recycling or file size overflow differs\n", stderr);
    return ok;
}
