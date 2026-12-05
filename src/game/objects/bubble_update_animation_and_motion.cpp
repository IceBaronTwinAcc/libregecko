#include "gex/game/globals.h"
#include "gex/engine/level_api.h"
#include "gex/game/gob.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"
extern "C" {
int GOB_LandedOnContoursWithOffset(void *, GXObject *);

void bubble_update_animation_and_motion(GXObject *bubble) {
    int shouldRemove = 0;
    if (++bubble->gob_work1 >= 5) {
        int frame = bubble->gob_currentFrameIndex + 1;
        bubble->gob_work1 = 0;
        bubble->gob_currentFrameIndex = frame;
        if (!GOB_GetCurrentFrame(bubble))
            shouldRemove = 1;
    }

    int tile = M1_GetBlockAttributeIDAtPos(gBlockAnims, bubble->gob_xpos, bubble->gob_ypos);
    switch (tile) {
    case 0x54:
        bubble->gob_xpos -= 0x20000;
        break;
    case 0x55:
        bubble->gob_xpos += 0x20000;
        break;
    default:
        shouldRemove = 1;
        break;
    }

    if (!shouldRemove && GOB_LandedOnContoursWithOffset(gBlockAnims, bubble)) {
        int oldY = bubble->gob_ypos;
        bubble->gob_ypos = oldY + ((gGameFrameCounter << 29) >> 31 & 0xffff0000) - 0x80000;
        GOB_DisplayObject(bubble);
        bubble->gob_ypos = oldY;
    } else {
        GOB_RemoveObject(bubble);
    }
}
}