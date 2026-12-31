#include "gex/engine/block_requests.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/script_images.h"
#include "gex/engine/cache_tag.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <new>
#include <unordered_map>

namespace gex {
namespace {
using CacheTags = std::unordered_map<const unsigned char *, std::array<unsigned char, 2>>;
struct SectorTableOwner {
    unsigned char **sectors;
    int count;
    SectorTableOwner *next;
    const unsigned char *mapped;
    uint32_t mapped_size;
    CacheTags *cache_tags;
};

SectorTableOwner *sector_tables;
uintptr_t mapped_lower = ~uintptr_t(0), mapped_upper;

void include_mapping(const SectorTableOwner &owner) {
    const auto first = reinterpret_cast<uintptr_t>(owner.mapped);
    const auto span = owner.mapped_size - 2;
    const auto last = first > ~uintptr_t(0) - span ? ~uintptr_t(0) : first + span;
    mapped_lower = std::min(mapped_lower, first);
    mapped_upper = std::max(mapped_upper, last);
}

unsigned char *mapped_cache_tag(const unsigned char *address) {
    const auto location = reinterpret_cast<uintptr_t>(address);
    if (location < mapped_lower || location > mapped_upper)
        return const_cast<unsigned char *>(address);
    for (auto *owner = sector_tables; owner; owner = owner->next) {
        const auto base = reinterpret_cast<uintptr_t>(owner->mapped);
        if (!owner->mapped || location < base || location - base > owner->mapped_size - 2)
            continue;
        if (!owner->cache_tags)
            owner->cache_tags = new (std::nothrow) CacheTags;
        if (!owner->cache_tags) {
            gex_cdio_debug("Read-only archive cache-tag allocation failed\n");
            gex_debug_break();
            std::abort();
        }
        const auto found = owner->cache_tags->find(address);
        if (found != owner->cache_tags->end())
            return found->second.data();
        return owner->cache_tags->emplace(address, std::array<unsigned char, 2>{{address[0], address[1]}})
            .first->second.data();
    }
    return const_cast<unsigned char *>(address);
}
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
    owner->mapped = nullptr;
    owner->mapped_size = 0;
    owner->cache_tags = nullptr;
    owner->next = sector_tables;
    sector_tables = owner;
    return owner->sectors;
}

unsigned char **map_sector_table(const unsigned char *data, uint32_t size) {
    const auto count = static_cast<int>((uint64_t{size} + retail_block_bytes - 1) / retail_block_bytes);
    if (!data || !count || size < (uint64_t{static_cast<unsigned>(count)} + 1) * retail_block_word_bytes + 4)
        return nullptr;
    auto **table = allocate_sector_table(count);
    if (!table)
        return nullptr;
    auto *owner = sector_tables;
    owner->mapped = data;
    owner->mapped_size = size;
    include_mapping(*owner);
    for (int i = 0; i < count; ++i)
        table[i] = const_cast<unsigned char *>(data + static_cast<size_t>(i) * retail_block_bytes);
    detail::cache_tag_mapper() = mapped_cache_tag;
    return table;
}

bool is_mapped_sector_table(unsigned char **table) {
    for (auto *owner = sector_tables; owner; owner = owner->next)
        if (owner->sectors == table)
            return owner->mapped != nullptr;
    return false;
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
    delete owner->cache_tags;
    gex_deallocate(table);
    gex_deallocate(owner);
    bool has_mapping = false;
    mapped_lower = ~uintptr_t(0);
    mapped_upper = 0;
    for (auto *remaining = sector_tables; remaining; remaining = remaining->next)
        if (remaining->mapped) {
            has_mapping = true;
            include_mapping(*remaining);
        }
    if (!has_mapping)
        detail::cache_tag_mapper() = nullptr;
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
