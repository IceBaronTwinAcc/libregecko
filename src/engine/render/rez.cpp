#include "gex/engine/render_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/player_api.h"

// --- rez_in_draw ---
typedef unsigned int Word;

extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void RezInit(void);
void object_apply_depth_scale_and_draw_offset(GXObject *);
void object_draw_transformed_if_needed(GXObject *);
void RezInDraw2(GXObject *);

void RezInDraw(GXObject *object) {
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

    frame = object->gob_flashTime;
    image = (&gGraphicsRezAnimationTint - 10)[frame];
    object->gob_flashTime = frame + 1;
    if (image) {
        object->gob_rect = image;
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
        object->set_draw_fn(&RezInDraw2);
        object->gob_flashTime = 0;
        if (parent != 0) {
            object->gob_xpos = originalX;
            object->gob_ypos = originalY;
        }
        RezInDraw2(object);
    }

    if (parent != 0) {
        object->gob_xpos = originalX;
        object->gob_ypos = originalY;
    }
}
}

// --- rez_in_object ---
extern "C" {
extern "C" void RezInObject(GXObject *object) {
    object->set_draw_fn(&RezInDraw);
    object->gob_flashTime = 0;
}
}

// --- rez_out_all ---
extern "C" {
extern int gRezAnimationFrame;
extern int gRezAnimationStartFrame;

void RezOutAll(GXObject *object) {
    if (object->sibling() != nullptr) {
        RezOutAll(object->sibling());
    }
    if (object->child() != nullptr) {
        RezOutAll(object->child());
    }
    if ((object->gob_flags2 & 0x10) == 0) {
        if (gPlayerObject != (void *)0x0) {
            if (gGameFrameCounter - gRezAnimationStartFrame > 0xf) {
                gRezAnimationFrame = 0;
            }
            gRezAnimationFrame = gRezAnimationFrame + 1;
            if (gRezAnimationFrame >= 3) {
                VFX_Play(0x15);
            }
        }
        object->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
        object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
        CLD_RemoveObjectCollision(object);
    }
    RezOutObject(object);
}
}

// --- rez_out_object ---
extern "C" {
extern "C" void RezOutObject(GXObject *object) {
    object->set_draw_fn(&RezOutDraw);
    object->gob_flashTime = 0;
}
}
