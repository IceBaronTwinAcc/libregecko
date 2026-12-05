#include "gex/game/object.h"
#include "gex/engine/render_api.h"
typedef unsigned int Word;
extern "C" {

void RezInit(void);
void object_apply_depth_scale_and_draw_offset(GXObject *);
void object_draw_transformed_if_needed(GXObject *);
void RezOutDraw2(GXObject *);
void RezOutDraw(GXObject *object) {
    Word originalX, originalY;
    GXObject *parent = object->parent();
    Word savedX, savedY, savedWidth, savedHeight;
    Word frame;
    Word image;
    RezInit();
    Word dx = 0;
    if (parent != 0) {
        Word dy = 0;
        originalX = object->gob_xpos;
        originalY = object->gob_ypos;
        while (parent->parent() != 0) {
            dx += parent->gob_xpos;
            dy += parent->gob_ypos;
            parent = parent->parent();
        }
        object->gob_xpos = parent->gob_xpos + originalX + dx;
        object->gob_ypos = parent->gob_ypos + originalY + dy;
    }
    image = gGraphicsRezOutFrameColors[object->gob_flashTime];
    if (image) {
        if (object->gob_flags2 & 0x40) {
            savedX = object->gob_xpos;
            savedY = object->gob_ypos;
            savedWidth = object->gob_xScale;
            savedHeight = object->gob_yScale;
            object_apply_depth_scale_and_draw_offset(object);
        }
        frame = object->gob_flashTime;
        object->gob_rect = *(&gGraphicsRezAnimationTint - frame);
        object->gob_flashTime = frame + 1;
        object->set_plut(nullptr);
        object_draw_transformed_if_needed(object);
        object->gob_rect = image;
        object->set_plut(&gRezNoisePalette.noise);
        object_draw_transformed_if_needed(object);
        if (object->gob_flags2 & 0x40) {
            object->gob_xpos = savedX;
            object->gob_ypos = savedY;
            object->gob_xScale = savedWidth;
            object->gob_yScale = savedHeight;
        }
    } else {
        object->gob_flashTime = 0;
        object->set_draw_fn(&RezOutDraw2);
        if (parent != 0) {
            object->gob_xpos = originalX;
            object->gob_ypos = originalY;
        }
        RezOutDraw2(object);
    }
    if (parent != 0) {
        object->gob_xpos = originalX;
        object->gob_ypos = originalY;
    }
}
}
