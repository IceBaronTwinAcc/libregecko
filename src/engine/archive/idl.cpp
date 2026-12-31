#include "gex/engine/archive_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/image_cache.h"
#include "gex/game/globals.h"
#include "gex/platform/fs.h"

namespace {
void *owned_idl_image;
}

extern "C" void idl_close_archive_file(void) {
    if (owned_idl_image)
        free_memory(owned_idl_image);
    owned_idl_image = nullptr;
    gIDL = nullptr;
}

// --- idl_free ---
extern "C" {
extern "C" void IDL_Free() {
    if (gArchiveIdlPointer != 0) {
        image_cache_release_level_object_entries(static_cast<Glob *>(gArchiveIdlPointer));
        BLOC_FreeBlocks(gArchiveIdlResourceBuffer);
        gArchiveIdlResourceBuffer = nullptr;
        gArchiveIdlPointer = 0;
        gArchiveIdlInputCursor = 0;
        gArchiveIdlResourceId = 0;
    }
}
}

// --- idl_open_directory ---

extern "C" char kStrArchiveStartupAssetsIdlGex000Idl[];

extern "C" int idl_open_archive_file(void) {
    idl_close_archive_file();
    gArchiveIdlDirectory->count = 0;
    gArchiveIdlDirectory->mode = gex::ArchiveMode::LooseFiles;
    void *idlFileHandle = CDIO_FileOpen(kStrArchiveStartupAssetsIdlGex000Idl);
    int idlFileSize = CDIO_FileSize(idlFileHandle);
    const auto mapped = gex::map_asset_memory(idlFileHandle);
    if (mapped.data && mapped.size == static_cast<std::uint32_t>(idlFileSize)) {
        gIDL = mapped.data;
    } else {
        owned_idl_image = MEM_AllocMem(idlFileSize);
        CDIO_FileRead(idlFileHandle, owned_idl_image, idlFileSize);
        gIDL = static_cast<const unsigned char *>(owned_idl_image);
    }
    CDIO_FileClose(idlFileHandle);
    return 1;
}

// --- idl_open_resource ---
extern "C" {

extern "C" void idl_load_resource_blocks(int resourceId) {
    if (gArchiveIdlPointer == 0 && gArchiveIdlLoadPending == 0 && gLevelFileLoaded != 0) {
        BLOC_LoadBlocks(gIDLDir, resourceId, &gArchiveIdlResourceBuffer, &gArchiveIdlInputCursor);
        gArchiveIdlResourceId = resourceId;
        gArchiveIdlLoadPending = 1;
    }
}
}

// --- idl_resolve ---
extern "C" {
extern "C" int IDL_Resolve() {
    if (gArchiveIdlPointer == 0 && gArchiveIdlLoadPending != 0) {
        if (gArchiveIdlInputCursor == 0) {
            return 0;
        }
        if (gDebugVar > 2) {
            TracePrintf_Debug(kStrArchiveRuntimeLoadedIdle, gArchiveIdlResourceId);
        }
        gArchiveIdlLoadPending = 0;
        gArchiveIdlPointer =
            GOB_ResolveLoadObject(gArchiveIdlResourceBuffer, gex::archive_word(gArchiveIdlInputCursor));
    }
    return 1;
}
}

// --- idl_set_idle ---
extern "C" {
extern "C" void IDL_SetIdle(int resourceId) {
    int g = gArchiveIdlResourceId;
    if (g == resourceId)
        return;
    IDL_Free();
    idl_load_resource_blocks(resourceId);
}
}
