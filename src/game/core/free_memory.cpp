#include "gex/engine/archive_api.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/timer.h"

// Tracked-memory free path.
// The original invalid-pointer path contains an inline INT 3. This source
// uses the PAL debug break to preserve the observable breakpoint without
// adding inline assembly to a baseline function translation unit.
extern "C" {

void free_memory(void *memory) {
    for (int index = 0; index < 32; ++index) {
        if (gArchiveAllocationPointers[index] == memory) {
            gArchiveAllocationPointers[index] = 0;
            --gArchiveFreeMemoryMarker;
            gex_deallocate(memory);
            return;
        }
    }
    gex_cdio_debug(kStrArchiveRuntimeUnknownAllocation);
    gex_debug_break();
}
}
