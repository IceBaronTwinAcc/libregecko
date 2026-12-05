#include "gex/engine/block_requests.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/script_images.h"

#include <algorithm>
#include <functional>

namespace gex {
namespace {
struct SectorTableOwner {
    unsigned char **sectors;
    int count;
    SectorTableOwner *next;
};

SectorTableOwner *sector_tables;
} // namespace

unsigned char **allocate_sector_table(int count) {
    if (count < 0 || static_cast<size_t>(count) > SIZE_MAX / sizeof(unsigned char *) - 1) {
        gex_cdio_debug("Invalid block sector table size\n");
        return nullptr;
    }
    const auto slots = static_cast<size_t>(count) + 1;
    auto *owner = static_cast<SectorTableOwner *>(gex_allocate(sizeof(SectorTableOwner), false));
    if (!owner)
        return nullptr;
    owner->sectors = static_cast<unsigned char **>(gex_allocate(slots * sizeof(*owner->sectors), false));
    if (!owner->sectors) {
        gex_deallocate(owner);
        return nullptr;
    }
    std::fill_n(owner->sectors, slots, nullptr);
    owner->count = count;
    owner->next = sector_tables;
    sector_tables = owner;
    return owner->sectors;
}

unsigned char **find_sector_table(const void *asset) {
    const auto *address = static_cast<const unsigned char *>(asset);
    const std::less<const unsigned char *> precedes;
    for (auto *owner = sector_tables; owner; owner = owner->next) {
        for (int i = 0; i < owner->count; ++i) {
            const auto *sector = owner->sectors[i];
            if (sector && !precedes(address, sector) && precedes(address, sector + retail_block_bytes))
                return owner->sectors;
        }
    }
    return nullptr;
}

void release_sector_table(unsigned char **table) {
    auto **link = &sector_tables;
    while (*link && (*link)->sectors != table)
        link = &(*link)->next;
    if (!*link) {
        gex_cdio_debug("Unknown block sector table");
        return;
    }
    release_glob_runtime(table);
    auto *owner = *link;
    for (int i = 0; i < owner->count; ++i)
        unregister_script_image(owner->sectors[i]);
    *link = owner->next;
    gex_deallocate(table);
    gex_deallocate(owner);
}

void close_sector_tables() {
    while (sector_tables)
        release_sector_table(sector_tables->sectors);
}
} // namespace gex

extern "C" {
volatile int nFileHandles;
void *gArchiveFileHandles[8];
char gArchiveFileAccessErrorMessage[] = "GEX asset file access failed";
char kStrArchiveRuntimeCDIOUnknownFileHandleUsedFileClose[] = "CDIO: Unknown FileHandle used in FileClose\n";
int gArchiveCurrentFileSize;
int gArchiveFreeMemoryMarker;
void *gArchiveAllocationPointers[32];
char kStrArchiveRuntimeLEVGex3LEV[32] = "LEV\\GEX%.3d.LEV";
char kStrArchiveRuntimeAllocationTableFull[] = "allocation table full";
char kStrArchiveRuntimeUnknownAllocation[] = "unknown allocation";
char WINSTRING_Memory_Error[] = "allocation failed";
int gNextReadRequestIndex;
int gArchiveLevelFileFieldOne;
int gArchiveCurrentBlockIndex;
int gNumReadRequests;
int gArchiveCurrentBlockNumber;
int gArchiveLevelFileFieldFour;
int gArchiveLevelFileFieldFive;
int gArchiveLoadedBlockCount;
int gDRAMBlockSize = 0x114000;
int gVRAMBlockSize = 0x86000;
int gNumFreeDRAMBlocks;
int nblocksFree;
int gHasBlocks;
unsigned char **gFreeBlockTable;
void *gVRAMBlocks;
void *gDRAMBlocks;
gex::BlockLoadRequest gArchiveBlockLoadRequests[10];
gex::BlockSectorRead READ_REQUEST_2_ARRAY[9];
int gArchiveIdlLoadPending, gArchiveIdlResourceId;
unsigned char *gArchiveIdlInputCursor;
unsigned char **gArchiveIdlResourceBuffer;
void *gArchiveIdlPointer;
extern const char kStrArchiveRuntimeLoadedIdle[] = "Loaded Idle #%ld\n";
char kStrArchiveRuntimeNotEnoughBlocks[] = "not enough blocks";
char kStrArchiveRuntimeSchedulingBlock[] = "scheduling block";
char kStrArchiveRuntimeReadingBlock[] = "reading block";
}
