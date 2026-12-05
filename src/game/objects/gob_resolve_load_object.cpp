#include "gex/engine/debug.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/glob_runtime.h"

extern "C" Glob *GOB_ResolveLoadObject(unsigned char **sectors, uint32_t offset) {
    auto *asset = LINK_RESOLVE(sectors, offset);
    auto *glob = gex::build_glob(sectors, asset);
    TracePrintf_Debug("GLOB %p: animations %p, scripts %p\n", static_cast<void *>(glob),
                      static_cast<void *>(glob->gxlob_anims), static_cast<void *>(glob->gxlob_scripts));
    return glob;
}
