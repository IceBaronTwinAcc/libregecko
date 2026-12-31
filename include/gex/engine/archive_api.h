#pragma once

#include <cstdint>

extern "C" {
extern unsigned char **gArchiveCurrentObjectLoadBuffer;
extern volatile int nFileHandles;
extern void *gArchiveFileHandles[8];
extern char gArchiveFileAccessErrorMessage[];
extern int gArchiveCurrentFileSize;
extern int gArchiveFreeMemoryMarker;
extern void *gArchiveAllocationPointers[32];
extern const unsigned char *gIDL;
extern char kStrArchiveRuntimeLEVGex3LEV[32];
extern char kStrArchiveRuntimeAllocationTableFull[];
extern char kStrArchiveRuntimeUnknownAllocation[];
extern char WINSTRING_Memory_Error[];
extern int gNextReadRequestIndex;
extern int gArchiveLevelFileFieldOne;
extern int gArchiveCurrentBlockIndex;
extern int gNumReadRequests;
extern int gArchiveCurrentBlockNumber;
extern int gArchiveLevelFileFieldFour;
extern int gArchiveLevelFileFieldFive;
extern int gArchiveLoadedBlockCount;
extern int gDRAMBlockSize;
extern int gVRAMBlockSize;
extern int gNumFreeDRAMBlocks;
extern int nblocksFree;
extern int gHasBlocks;
extern unsigned char **gFreeBlockTable;
extern void *gVRAMBlocks;
extern void *gDRAMBlocks;
extern int gArchiveIdlLoadPending;
extern int gArchiveIdlResourceId;
extern unsigned char *gArchiveIdlInputCursor;
extern unsigned char **gArchiveIdlResourceBuffer;
extern void *gArchiveIdlPointer;
extern const char kStrArchiveRuntimeLoadedIdle[];
extern char kStrArchiveRuntimeNotEnoughBlocks[];
extern char kStrArchiveRuntimeSchedulingBlock[];
extern char kStrArchiveRuntimeReadingBlock[];
extern char kStrArchiveRuntimeCDIOUnknownFileHandleUsedFileClose[];
void *MEM_AllocMem(int allocationSize);
void free_memory(void *memory);
void FILE_Close(void *fileHandle);
int FILE_ReadMaybeFromIDL(void *member, void *buffer, std::uint32_t bytes);
void IDL_Free(void);
void idl_close_archive_file(void);
void idl_load_resource_blocks(int resourceId);
void CDIO_FileClose(void *fileHandle);
void BLOC_FreeBlocks(unsigned char **levelDataArray);
}
