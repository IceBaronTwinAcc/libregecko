#include "gex/game/gob.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"

// --- vcr_clid ---
extern "C" {
extern "C" void VCRClid(void **p1, int *p2) {
    if (*p2) {
        CollectAnItem(3);
        GOB_RemoveObject(reinterpret_cast<GXObject *>(p1));
    }
}
}

// --- vcr_do_it ---
extern "C" {
extern unsigned gInputRecordedSampleCount;
void VCRDoIt(GXObject *object) {
    unsigned count = --object->gob_work0;
    if ((int)count < 0) {
        count = gInputRecordedSampleCount;
        unsigned next = object->gob_currentFrameIndex + 1u;
        object->gob_work0 = count;
        object->gob_currentFrameIndex = next;
    }
}
}

// --- vcr_draw ---
extern "C" {
extern "C" void VCRDraw(void *object) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}

// --- vcr_init ---
extern "C" {
extern "C" void VCRInit(void **object) {
    unsigned int *pendingRewardEntry = object256_draw_palette_table;
    do {
        if (*pendingRewardEntry == 3) {
            GOB_RemoveObject(reinterpret_cast<GXObject *>(object));
            return;
        }
        pendingRewardEntry++;
    } while (pendingRewardEntry < object256_draw_palette_table + 6);
}
}
