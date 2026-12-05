#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/render_api.h"

// --- remote_collection_status_icon_do_it_section ---

extern "C" {
GXObject *GOB_FindWithWork0(int type, unsigned int work0);
void remote_collection_status_icon_do_it(GXObject *gob) {
    GXObject *source;
    unsigned int remote;
    unsigned int flags;
    if (gob->gob_work1 & 2) {
        source = GOB_FindWithWork0(0xdc, gob->gob_work0 & 0xffff);
        remote = source->gob_work1;
        flags = source->gob_work3;
        if ((flags & 0x200) && (flags & 0x400) && (gLevelRemoteCollectionFlags[remote] & 3) != 3) {
            gob->gob_work1 |= 1;
            if (gob->gob_work2 & 2)
                gob->gob_currentFrameIndex = 0;
            else
                gob->gob_currentFrameIndex = -1;
        } else if ((flags & 0x200) && !(flags & 0x400) && (gob->gob_work2 & 2))
            gob->gob_currentFrameIndex = -1;
        gob->gob_work0 = (gob->gob_work0 & 0xffff) | (remote << 16);
        gob->gob_work1 &= ~2;
    } else if ((gob->gob_work1 & 1) &&
               (gLevelRemoteCollectionFlags[static_cast<unsigned int>(gob->gob_work0) >> 16] & 1)) {
        if (gob->gob_work2 & 2)
            gob->gob_currentFrameIndex = -1;
        else {
            gob->gob_currentFrameIndex = 0;
            if (!(gob->gob_work2 & 1))
                RezInObject(gob);
        }
        gob->gob_work1 &= ~1;
    }
}
}

// --- remote_collection_status_icon_draw_section ---

extern "C" void remote_collection_status_icon_draw(GXObject *gob) {
    int cnt;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    cnt = gob->gob_currentFrameIndex;
    if (cnt != -1) {
        int sum = gob->gob_work3 + gob->gob_work4;
        int hi = sum >> 16;
        gob->gob_work4 = sum;
        gob->gob_currentFrameIndex = cnt + hi;
        if ((sum & ~0xffff) > 0x10000) {
            gob->gob_work4 = 0;
        }
    }
}

// --- remote_collection_status_icon_init_section ---
extern "C" {
extern "C" void remote_collection_status_icon_init(GXObject *gob) {
    gob->gob_work1 |= 2;
}
}
