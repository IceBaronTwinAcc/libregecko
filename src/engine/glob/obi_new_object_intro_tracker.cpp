#include "gex/engine/archive_api.h"
#include "gex/game/object_intro_data.h"

#include <new>

extern "C" ObjectIntroTracker *OBI_NewObjectIntroTracker(unsigned char *objects, int count,
                                                         ObjectIntroCallback callback, int width, int height, int unk0c,
                                                         int unk10, int radius, int remove_radius) {
    ObjectIntroTracker input{};
    input.objects = objects;
    input.callback = callback;
    input.count = count;
    gex::validate_intro(input);
    auto *storage = MEM_AllocMem(sizeof(ObjectIntroTracker));
    if (!storage)
        return nullptr;
    auto *tracker = new (storage) ObjectIntroTracker{};
    tracker->objects = objects;
    tracker->count = count;
    OBI_InitializeObjectIntroTracker(tracker, callback, width, height, unk0c, unk10, radius, remove_radius);
    return tracker;
}
