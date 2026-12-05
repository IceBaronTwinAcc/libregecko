#include "gex/game/object.h"
#include "gex/game/object_definitions.h"
#include "gex/engine/render_api.h"
typedef unsigned int Word;
extern "C" {

void RezInit(void);
void object_apply_depth_scale_and_draw_offset(GXObject *);
void object_draw_transformed_if_needed(GXObject *);
void GOB_Remove(GXObject *);
void RezOutDraw2(GXObject *object) {
    Word originalX, originalY;
    GXObject *parent = object->parent();
    Word savedX, savedY, savedWidth, savedHeight;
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
        object->gob_ypos = (Word)((int)(parent->gob_ypos + dy) + (int)originalY);
    }
    Word frame = object->gob_flashTime;
    if (frame <= 10) {
        object->gob_rect = *(&gGraphicsRezAnimationTint - frame);
        object->gob_flashTime = frame + 1;
        object->set_plut(&gRezNoisePalette.noise);
        if (object->gob_flags2 & 0x40) {
            savedX = object->gob_xpos;
            savedY = object->gob_ypos;
            savedWidth = object->gob_xScale;
            savedHeight = object->gob_yScale;
            object_apply_depth_scale_and_draw_offset(object);
        }
        object_draw_transformed_if_needed(object);
        if (object->gob_flags2 & 0x40) {
            object->gob_xpos = savedX;
            object->gob_ypos = savedY;
            object->gob_xScale = savedWidth;
            object->gob_yScale = savedHeight;
        }
    } else {
        object->gob_flashTime = 0;
        object->gob_rect = 0;
        object->set_plut(nullptr);
        object->set_draw_fn(kGameObjectDefinitions[object->gob_type].draw);
        if ((object->gob_flags2 & 0x10) == 0)
            GOB_Remove(object);
    }
    if (parent != 0) {
        object->gob_xpos = originalX;
        object->gob_ypos = originalY;
    }
}
}
