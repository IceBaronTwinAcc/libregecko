#include "gex/engine/image_cache.h"
extern "C" {

extern "C" void OBT_FreeObjectTextureMaps() {
    if (gGobTextureCacheEntries != 0)
        gGobTextureCacheEntries = 0;
}
}
