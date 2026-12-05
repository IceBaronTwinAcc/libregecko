#include "gex/game/object.h"
#include "gex/game/object_definitions.h"
#include "gex/engine/render_api.h"
typedef void (*DrawProc)(GXObject *);

extern "C" {

void RezInit(void);
void object_apply_depth_scale_and_draw_offset(GXObject *);
void object_draw_transformed_if_needed(GXObject *);
}

extern "C" void RezInDraw2(GXObject *obj) {
    int oldX, oldY;
    GXObject *parent = obj->parent();
    int savedX, savedY, savedW, savedH;
    int sumX, sumY;
    RezInit();
    if (parent) {
        sumX = 0;
        sumY = 0;
        oldX = obj->gob_xpos;
        oldY = obj->gob_ypos;
        if (parent->parent())
            do {
                sumX += parent->gob_xpos;
                sumY += parent->gob_ypos;
                parent = parent->parent();
            } while (parent->parent());
        obj->gob_xpos = parent->gob_xpos + sumX + oldX;
        obj->gob_ypos = parent->gob_ypos + sumY + (unsigned)oldY;
    }
    unsigned resource = gGraphicsRezOutFrameColors[obj->gob_flashTime];
    if (resource) {
        if (obj->gob_flags2 & 0x40) {
            savedX = obj->gob_xpos;
            savedY = obj->gob_ypos;
            savedW = obj->gob_xScale;
            savedH = obj->gob_yScale;
            object_apply_depth_scale_and_draw_offset(obj);
        }
        obj->set_plut(nullptr);
        obj->gob_rect = resource;
        object_draw_transformed_if_needed(obj);
        resource = *(&gGraphicsRezAnimationTint - obj->gob_flashTime);
        obj->set_plut(&gRezNoisePalette.noise);
        obj->gob_rect = resource;
        object_draw_transformed_if_needed(obj);
        if (obj->gob_flags2 & 0x40) {
            obj->gob_xpos = savedX;
            obj->gob_ypos = savedY;
            obj->gob_xScale = savedW;
            obj->gob_yScale = savedH;
        }
        ++obj->gob_flashTime;
    } else {
        DrawProc draw = reinterpret_cast<DrawProc>(kGameObjectDefinitions[obj->gob_type].draw);
        obj->gob_rect = 0;
        obj->set_plut(nullptr);
        obj->set_draw_fn(draw);
        obj->gob_flashTime = 0;
        draw(obj);
    }
    if (parent) {
        obj->gob_xpos = oldX;
        obj->gob_ypos = oldY;
    }
}
