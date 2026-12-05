#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/core_api.h"
#include "gex/game/object_api.h"

// --- bobbing_scene_decoration_do_it_section ---
extern "C" {
extern int gObject231VerticalBobOffsets[];
void bobbing_scene_decoration_do_it(GXObject *gob) {
    if ((int)gob->gob_work0 == 1) {
        gob->gob_currentFrameGroup = 0;
    } else {
        int v = (int)gob->gob_currentFrameIndex + 1;
        gob->gob_currentFrameIndex = static_cast<int32_t>(v);
        if (v >= 3)
            gob->gob_currentFrameIndex = 0;
    }
    {
        int v = (int)gob->gob_work6 - 1;
        gob->gob_work6 = static_cast<int32_t>(v);
        if (v <= 0) {
            gob->gob_work6 = static_cast<int32_t>(3);
            int next = (int)gob->gob_work5 + 1;
            gob->gob_work5 = static_cast<int32_t>(next);
            if (next == 10)
                gob->gob_work5 = 0;
            gob->gob_ypos = gob->gob_ypos + (gObject231VerticalBobOffsets[gob->gob_work5] << 16);
        }
    }
}
}

// --- bobbing_scene_decoration_draw_section ---
extern "C" {

void bobbing_scene_decoration_draw(GXObject *gob) {
    int32_t savedX = gob->gob_xpos;
    int32_t savedY = gob->gob_ypos;
    int32_t savedXScale = gob->gob_xScale;
    int32_t savedYScale = gob->gob_yScale;

    object_apply_depth_scale_and_draw_offset(gob);
    if (gObject231VisibleLeftBound <= (int)gob->gob_xpos && (int)gob->gob_xpos < gObject231VisibleRightBound &&
        gObject231VisibleTopBound <= (int)gob->gob_ypos && (int)gob->gob_ypos < gObject231VisibleBottomBound) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    }

    gob->gob_xpos = savedX;
    gob->gob_ypos = savedY;
    gob->gob_xScale = savedXScale;
    gob->gob_yScale = savedYScale;
}
}

// --- bobbing_scene_decoration_init_section ---
extern "C" {
void bobbing_scene_decoration_init(GXObject *gob) {
    gob->gob_flags2 |= 0x40;
    gob->gob_work5 = crt_generate_rand() % 10;
    gob->gob_work6 = 3;
}
}
