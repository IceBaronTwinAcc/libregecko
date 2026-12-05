#include "gex/game/object.h"
#include "gex/game/object_api.h"
extern "C" {
void depth_scaled_object_draw(GXObject *gob) {
    int xpos = gob->gob_xpos;
    int ypos = gob->gob_ypos;
    int xScale = gob->gob_xScale;
    int yScale = gob->gob_yScale;
    gob->gob_flags2 |= 0x40;
    object_apply_depth_scale_and_draw_offset(gob);
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    gob->gob_xpos = xpos;
    gob->gob_ypos = ypos;
    gob->gob_xScale = xScale;
    gob->gob_yScale = yScale;
}
}
