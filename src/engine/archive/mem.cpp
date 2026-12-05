#include "gex/engine/archive_api.h"
#include "gex/platform/timer.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/engine/script_returns.h"

// --- mem_alloc_mem ---
extern "C" {

void WinShowError(int dialogType, const char *formatString, ...);

void *MEM_AllocMem(int allocationSize) {
    void *allocatedMemory;
    int allocationIndex;
    void **allocationSlot;
    do {
        allocatedMemory = gex_allocate(allocationSize, true);
        if (allocatedMemory != 0) {
            if (gArchiveFreeMemoryMarker != 0x20) {
                gArchiveFreeMemoryMarker++;
                allocationIndex = 0;
                if (gArchiveAllocationPointers[0] != 0) {
                    allocationSlot = gArchiveAllocationPointers;
                    do {
                        allocationSlot++;
                        allocationIndex++;
                    } while (*allocationSlot != 0);
                }
                gArchiveAllocationPointers[allocationIndex] = allocatedMemory;
            } else {
                gex_cdio_debug(kStrArchiveRuntimeAllocationTableFull);
                gex_debug_break();
            }
        } else {
            WinShowError(1, WINSTRING_Memory_Error);
        }
    } while (allocatedMemory == 0);
    return allocatedMemory;
}
}

// --- mem_de_init ---
extern "C" {

void MEM_DeInit(void) {
    gex::close_script_return_stacks();
    void **allocationEntry = gArchiveAllocationPointers;
    do {
        void *allocationHandle = *allocationEntry;
        if (allocationHandle) {
            gex_deallocate(allocationHandle);
            *allocationEntry = 0;
        }
        ++allocationEntry;
    } while (allocationEntry < gArchiveAllocationPointers + 32);
    gArchiveFreeMemoryMarker = 0;
}
}
