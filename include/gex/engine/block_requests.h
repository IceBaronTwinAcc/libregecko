#pragma once

#include "gex/engine/archive_file.h"

namespace gex {
struct BlockLoadRequest {
    unsigned char ***table_output;
    unsigned char **root_output;
    unsigned char **sectors;
    int remaining;
    int loaded;
    int total;
    ArchiveFile file;
    ArchiveDirectory *directory;
    int levelNumber;
    bool initialized;
};

struct BlockSectorRead {
    BlockLoadRequest *list;
    unsigned char *data;
    int index;
    bool busy;
};

constexpr unsigned retail_block_word_bytes = 4;
constexpr unsigned retail_block_bytes = 8192;

unsigned char **allocate_sector_table(int count);
unsigned char **map_sector_table(const unsigned char *data, uint32_t size);
bool is_mapped_sector_table(unsigned char **table);
unsigned char **find_sector_table(const void *asset);
void release_sector_table(unsigned char **table);
void close_sector_tables();
} // namespace gex

struct Glob;
extern "C" {
extern gex::BlockLoadRequest gArchiveBlockLoadRequests[10];
extern gex::BlockSectorRead READ_REQUEST_2_ARRAY[9];
void BLOC_Loaded(gex::BlockSectorRead *);
void BLOC_LoadBlocks(gex::ArchiveDirectory *, int, unsigned char ***, unsigned char **);
void BLOC_LoadReadOnlyBlocks(gex::ArchiveDirectory *, int, unsigned char ***, unsigned char **);
int M1_OpenLevelFile(gex::ArchiveDirectory *, int, unsigned char ***, unsigned char **);
unsigned char *LINK_RESOLVE(unsigned char **, uint32_t);
Glob *GOB_ResolveLoadObject(unsigned char **, uint32_t);
void BLOC_FreeBlocks(unsigned char **);
}
