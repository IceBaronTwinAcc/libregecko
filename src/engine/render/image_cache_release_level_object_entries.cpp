#include "gex/engine/glob_runtime.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/native_draw_cache.h"

extern "C" {

extern "C" void image_cache_release_level_object_entries(Glob *glob) {
    if (glob == nullptr || glob->gxlob_anims == nullptr)
        return;
    for (int i = 0; glob->gxlob_anims[i] != nullptr; ++i) {
        GXObFrame **entries = glob->gxlob_anims[i];
        for (int j = 0; entries[j] != nullptr; ++j) {
            GlobExtra **extras = entries[j]->extras;
            if (extras == nullptr)
                continue;
            for (int k = 0; extras[k] != nullptr; ++k) {
                GlobExtra *extra = extras[k];
                if (extra->image != nullptr)
                    image_cache_clear_linked_entry(extra->image);
                if (extra->palette != nullptr)
                    image_cache_release_draw_entry(reinterpret_cast<char *>(extra->palette));
            }
        }
    }
}
}
