#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/object_api.h"

extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,
// VC4 orders commutative operands/registers by internal symbol numbering,

int CLD_ComputeAnglePointsWithFrame(GXObject *gob, int originX, int originY, unsigned int angle, AnglePoints *points) {
    GXObject *parent;
    int originalX;
    int originalY;
    int x;
    GXObFrame *frame;
    int y;
    parent = gob->parent();
    if (gob->gob_currentFrameGroup >= 0 && gob->gob_currentFrameIndex >= 0) {
        frame = GOB_GetCurrentFrameWithDefault(gob);
        if (frame && static_cast<int32_t>(frame->flags) <= static_cast<int32_t>(frame->word8)) {
            points->frame = reinterpret_cast<int *>(frame);
            if (gob->gob_flags & 0x80000000) {
                points->x0 = -static_cast<int32_t>(frame->word8);
                points->x1 = -static_cast<int32_t>(frame->flags);
                points->x2 = -static_cast<int32_t>(frame->flags);
                points->x3 = -static_cast<int32_t>(frame->word8);
            } else {
                points->x0 = static_cast<int32_t>(frame->flags);
                points->x1 = static_cast<int32_t>(frame->word8);
                points->x2 = static_cast<int32_t>(frame->word8);
                points->x3 = static_cast<int32_t>(frame->flags);
            }
            if (gob->gob_flags & 0x40000000) {
                points->y0 = -static_cast<int32_t>(frame->word12);
                points->y1 = -static_cast<int32_t>(frame->word12);
                points->y2 = -static_cast<int32_t>(frame->word4);
                points->y3 = -static_cast<int32_t>(frame->word4);
            } else {
                points->y0 = static_cast<int32_t>(frame->word4);
                points->y1 = static_cast<int32_t>(frame->word4);
                points->y2 = static_cast<int32_t>(frame->word12);
                points->y3 = static_cast<int32_t>(frame->word12);
            }
            if (parent) {
                int dx;
                int dy;
                originalX = gob->gob_xpos;
                originalY = gob->gob_ypos;
                dx = 0;
                dy = 0;
                while (parent->parent()) {
                    dx += parent->gob_xpos;
                    dy += parent->gob_ypos;
                    parent = parent->parent();
                }
                x = parent->gob_xpos + dx + originalX;
                y = originalY + (parent->gob_ypos + dy);
            } else {
                x = gob->gob_xpos;
                y = gob->gob_ypos;
            }
            CLD_ApplyAngleToPoints(points, x, y, originX, originY, angle, gob->gob_xScale, gob->gob_yScale);
            return 1;
        }
        return 0;
    }
    return 0;
}
}
