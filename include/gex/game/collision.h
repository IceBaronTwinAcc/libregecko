#pragma once

#include <stdint.h>

// Native angle-edge record filled by CLD_ComputeAngleEdges.
// `frame` is a native pointer (no entity-ref encoding). Bounds are x: left/right,
// y: top/bottom, matching the 32-bit slots 6..9 used by the original code.
struct AngleEdges {
    int *frame;
    unsigned int angle;
    int x;
    int y;
    int flipX;
    int flipY;
    int left;
    int right;
    int top;
    int bottom;
};

// Native angle-point record: `in` corner points (x0..y3) followed by the
// transformed corners (rx0..ry3) written by CLD_ApplyAngleToPoints.
struct AnglePoints {
    void *frame;
    int x0, y0, x1, y1, x2, y2, x3, y3;
    int rx0, ry0, rx1, ry1, rx2, ry2, rx3, ry3;
};

extern "C" void CLD_ApplyAngleToPoints(AnglePoints *points, int stepX, int stepY, int originX, int originY, int angle,
                                       int xScale, int yScale);
// Hit callback payload: code/type header followed by both colliding edge records.
struct CollisionEvent {
    int code;
    int type;
    AngleEdges a;
    AngleEdges b;
};
