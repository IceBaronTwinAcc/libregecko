#include "gex/game/object.h"
#include "gex/game/object_api.h"
extern "C" void boss_draw_cycling_red_palette_overlay(GXObject *);

extern "C" void KFBossDraw(GXObject *object) {
    GXObject *parent = object->parent();
    if ((object->gob_flags2 & 0x40000) != 0)
        GOB_RezzifyObject(object);

    if (parent != nullptr) {
        int oldX = object->gob_xpos;
        int oldY = object->gob_ypos;
        int oldScaleX = object->gob_lastDrawX;
        int oldScaleY = object->gob_lastDrawY;
        int totalX = 0;
        int totalY = 0;
        GXObject *next = parent->parent();
        while (next != nullptr) {
            totalX += parent->gob_xpos;
            totalY += parent->gob_ypos;
            parent = next;
            next = parent->parent();
        }
        object->gob_xpos = parent->gob_xpos + totalX + oldX;
        object->gob_lastDrawX = object->gob_xpos;
        object->gob_ypos = parent->gob_ypos + totalY + oldY;
        object->gob_lastDrawY = object->gob_ypos;
        if ((object->gob_flags2 & 0x200000) != 0)
            boss_draw_cycling_red_palette_overlay(object);
        else
            GOB_DisplayObjectScaleAndRotate(object);
        object->gob_xpos = oldX;
        object->gob_ypos = oldY;
        object->gob_lastDrawX = oldScaleX;
        object->gob_lastDrawY = oldScaleY;
        return;
    }
    if ((object->gob_flags2 & 0x200000) != 0)
        boss_draw_cycling_red_palette_overlay(object);
    else
        GOB_DisplayObjectScaleAndRotate(object);
}