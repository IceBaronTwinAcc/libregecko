#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"
extern "C" {
void animated_object_draw(GXObject *gob) {
    int32_t objectFlags;
    int32_t saved_xpos, saved_ypos, saved_xScale, saved_yScale;
    if ((gob->gob_flags & 0x4000) != 0)
        GOB_PhysicsStepX(gob);
    if ((gob->gob_flags & 0x8000) != 0)
        GOB_PhysicsStepY(gob);
    objectFlags = gob->gob_state;
    if ((objectFlags & 0xf) != 0) {
        if ((objectFlags & 1) != 0) {
            gob->gob_work2 = gob->gob_work3 + gob->gob_work2;
            gob->gob_angle = gob->gob_work2 + gob->gob_angle;
            gob->gob_angle = gob->gob_angle & 0xff0000;
        }
        if ((objectFlags & 2) != 0) {
            gob->gob_work4 = gob->gob_work5 + gob->gob_work4;
            gob->gob_xScale = gob->gob_xScale + gob->gob_work4;
        }
        if ((objectFlags & 4) != 0) {
            gob->gob_work6 = gob->gob_work7 + gob->gob_work6;
            gob->gob_yScale = gob->gob_yScale + gob->gob_work6;
        }
    }
    if ((objectFlags & 0x10) != 0) {
        gob->gob_work1 = gob->gob_work1 + 1;
        if (gob->gob_work0 <= gob->gob_work1) {
            gob->gob_work1 = 0;
            gob->gob_currentFrameIndex = gob->gob_currentFrameIndex + 1;
            if ((objectFlags & 0x20) != 0) {
                if (GOB_GetCurrentFrame(gob) == 0) {
                    GOB_Remove(reinterpret_cast<GXObject *>(gob));
                    return;
                }
            }
        }
    }
    if (gob->gob_flashTime != 0) {
        gob->gob_flashTime = gob->gob_flashTime - 1;
        if (gob->gob_flashTime <= 0) {
            GOB_Remove(reinterpret_cast<GXObject *>(gob));
            return;
        }
    }
    if ((gob->gob_flags2 & 0x40) != 0) {
        saved_xpos = gob->gob_xpos;
        saved_ypos = gob->gob_ypos;
        saved_xScale = gob->gob_xScale;
        saved_yScale = gob->gob_yScale;
        object_apply_depth_scale_and_draw_offset(gob);
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
        gob->gob_xpos = saved_xpos;
        gob->gob_ypos = saved_ypos;
        gob->gob_xScale = saved_xScale;
        gob->gob_yScale = saved_yScale;
        return;
    }
    if (gob->gob_angle == 0 && (objectFlags & 6) == 0) {
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        return;
    }
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
}
}