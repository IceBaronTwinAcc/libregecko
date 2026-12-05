#include "gex/game/hit_area.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"

extern "C" {
void CLD_ComputeAnglePointsWithHitArea(GXObject *gob, GXHitArea *area, int originX, int originY, unsigned int angle,
                                       AnglePoints *points) {
    if (gob->gob_flags & 0x80000000) {
        points->x0 = -area->gxha_right;
        points->x1 = -area->gxha_left;
        points->x2 = -area->gxha_left;
        points->x3 = -area->gxha_right;
    } else {
        points->x0 = area->gxha_left;
        points->x1 = area->gxha_right;
        points->x2 = area->gxha_right;
        points->x3 = area->gxha_left;
    }
    if (gob->gob_flags & 0x40000000) {
        points->y0 = -area->gxha_bottom;
        points->y1 = -area->gxha_bottom;
        points->y2 = -area->gxha_top;
        points->y3 = -area->gxha_top;
    } else {
        points->y0 = area->gxha_top;
        points->y1 = area->gxha_top;
        points->y2 = area->gxha_bottom;
        points->y3 = area->gxha_bottom;
    }
    CLD_ApplyAngleToPoints(points, gob->gob_xpos, gob->gob_ypos, originX, originY, angle, gob->gob_xScale,
                           gob->gob_yScale);
}
}
