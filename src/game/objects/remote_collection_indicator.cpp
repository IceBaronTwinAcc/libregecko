#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/object.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/gob.h"

// --- remote_collection_indicator_do_it_section ---
extern "C" int gLevelRemoteCollectionDisplayState;

extern "C" void remote_collection_indicator_do_it(GXObject *obj) {
    unsigned int flags = obj->gob_work3;
    if ((flags & 0x200) != 0 && (flags & 0x400) != 0 &&
        (gex::byte_offset_ref<unsigned char>(reinterpret_cast<char *>(gLevelRemoteCollectionFlags) +
                                             static_cast<unsigned int>(obj->gob_work1)) &
         1) != 0) {
        if ((flags & 0x40000000) == 0) {
            SND_PlaySoundNoPosition(0x65, 0xff);
            obj->gob_currentFrameIndex = 0;
            RezInObject(obj);
        } else if ((flags & 0x20000000) != 0) {
            gLevelRemoteCollectionDisplayState = 1;
        }
        obj->gob_work3 &= 0xfffffbffu;
    }
}

// --- remote_collection_indicator_draw_section ---
extern "C" {
extern "C" void remote_collection_indicator_draw(void *object) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
}
}

#include "gex/game/object.h"
extern "C" {
extern int gLevelRemoteCollectionDisplayState;
void remote_collection_indicator_init(GXObject *gob) {
    int levelId = gob->gob_work1;
    if (levelId == -1)
        gob->gob_currentFrameIndex = -1;
    else if (gob->gob_work3 & 0x40000000) {
        gob->gob_currentFrameIndex = -1;
        if (gLevelRemoteCollectionFlags[levelId] & 1)
            gob->gob_work3 &= ~0x400;
        else
            gob->gob_work3 |= 0x400;
    } else if (gob->gob_work3 & 0x200) {
        if (gLevelRemoteCollectionFlags[levelId] & 1) {
            gob->gob_currentFrameIndex = 0;
            gob->gob_work3 &= ~0x400;
        } else {
            gob->gob_currentFrameIndex = -1;
            gob->gob_work3 |= 0x400;
        }
    } else
        gob->gob_currentFrameIndex = 0;
    if (gob->gob_work3 & 0x20000000) {
        if (gLevelRemoteCollectionFlags[levelId] & 1)
            gLevelRemoteCollectionDisplayState = 0;
        else
            gLevelRemoteCollectionDisplayState = -1;
    }
}
}