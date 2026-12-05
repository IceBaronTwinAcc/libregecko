#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"

extern "C" void DefDraw(GXObject *object) {
    unsigned int flashTime;
    int savedX;
    int savedY;
    int savedScaleOrRect;
    int savedRect;
    unsigned int updatedFlags;
    int ancestorYOffset;
    int drawX;
    int drawY;
    GXObject *parentObject;

    updatedFlags = object->gob_flags2;
    parentObject = object->parent();
    updatedFlags &= 0xfdffffff;
    object->gob_flags2 = updatedFlags;
    if ((updatedFlags & 0x100000) != 0) {
        object->gob_xold = object->gob_xpos;
        object->gob_yold = object->gob_ypos;
        object->gob_oldFlags = object->gob_flags;
        object->gob_oldGroup = object->gob_currentFrameGroup;
        object->gob_oldIndex = object->gob_currentFrameIndex;
        object->gob_leftEdge = 0;
        object->gob_rightEdge = 0;
        object->gob_topEdge = 0;
        flashTime = ((updatedFlags * 2 ^ updatedFlags) & 0x200) ^ updatedFlags;
        object->gob_bottomEdge = 0;
        object->gob_flags2 = flashTime;
        object->gob_flags2 = flashTime & 0xfffffeff;
        GOB_ProcessEvents(reinterpret_cast<GXObject *>(object));
        if (object->gob_f114 == -1)
            object->gob_f110 = 0;
        object->gob_f114 = -1;
    }
    if ((object->gob_flags2 & 0x80000U) == 0) {
        if (object->gob_flashTime > 0)
            object->gob_flashTime = object->gob_flashTime - 1;
        if ((object->gob_flags2 & 0x40000U) != 0)
            GOB_RezzifyObject(reinterpret_cast<GXObject *>(object));
        drawX = 0;
        if (parentObject != nullptr) {
            savedX = object->gob_xpos;
            savedY = object->gob_ypos;
            ancestorYOffset = 0;
            GXObject *chain = parentObject;
            while (chain->parent() != nullptr) {
                drawX = drawX + chain->gob_xpos;
                ancestorYOffset = ancestorYOffset + chain->gob_ypos;
                chain = chain->parent();
            }
            drawX = chain->gob_xpos + drawX + savedX;
            object->gob_xpos = drawX;
            drawY = savedY + chain->gob_ypos + ancestorYOffset;
            object->gob_ypos = drawY;
            if ((object->gob_flags2 & 0x40U) == 0) {
                flashTime = object->gob_flashTime;
                if (flashTime == 0 || (int)flashTime % 2 != 0) {
                    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
                } else {
                    drawY = object->gob_rect;
                    object->gob_rect = 0x1d001d00;
                    GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
                    object->gob_rect = drawY;
                }
            } else {
                savedScaleOrRect = object->gob_xScale;
                ancestorYOffset = object->gob_yScale;
                object->gob_lastDrawX = drawX;
                object->gob_lastDrawY = drawY;
                object_apply_depth_scale_and_draw_offset(object);
                flashTime = object->gob_flashTime;
                if (flashTime == 0 || (int)flashTime % 2 != 0) {
                    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
                } else {
                    savedRect = object->gob_rect;
                    object->gob_rect = 0x1d001d00;
                    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
                    object->gob_rect = savedRect;
                }
                object->gob_xpos = drawX;
                object->gob_ypos = drawY;
                object->gob_xScale = savedScaleOrRect;
                object->gob_yScale = ancestorYOffset;
            }
            object->gob_lastDrawX = object->gob_xpos;
            object->gob_lastDrawY = object->gob_ypos;
            object->gob_flags2 = object->gob_flags2 | 0x2000000;
            object->gob_xpos = savedX;
            object->gob_ypos = savedY;
            return;
        }
        if ((object->gob_flags2 & 0x40U) != 0) {
            drawY = object->gob_xpos;
            drawX = object->gob_ypos;
            savedX = object->gob_xScale;
            savedY = object->gob_yScale;
            object_apply_depth_scale_and_draw_offset(object);
            flashTime = object->gob_flashTime;
            if (flashTime == 0 || (int)flashTime % 2 != 0) {
                GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
            } else {
                savedScaleOrRect = object->gob_rect;
                object->gob_rect = 0x1d001d00;
                GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
                object->gob_rect = savedScaleOrRect;
            }
            object->gob_xpos = drawY;
            object->gob_ypos = drawX;
            object->gob_xScale = savedX;
            object->gob_yScale = savedY;
            return;
        }
        flashTime = object->gob_flashTime;
        if (flashTime != 0 && (int)flashTime % 2 == 0) {
            drawY = object->gob_rect;
            object->gob_rect = 0x1d001d00;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
            object->gob_rect = drawY;
            return;
        }
        GOB_DisplayObject(reinterpret_cast<GXObject *>(object));
    }
}
