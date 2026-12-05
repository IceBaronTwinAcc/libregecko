#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"
extern "C" {

void object_apply_depth_scale(GXObject *);
int camera_project_depth_scaled_x(int, unsigned int);
int camera_project_depth_scaled_y(int, unsigned int);
void camera_center_x_on_ordered_targets(int, int, int, unsigned int);
void camera_center_y_on_ordered_targets(int, int, int, unsigned int);
}
static int cameraXHistory[16], cameraYHistory[16];
#define sample(o, x, y)                                                                                                \
    do {                                                                                                               \
        int a = (o)->gob_xpos, b = (o)->gob_ypos, c = (o)->gob_xScale, d = (o)->gob_yScale, e = (o)->gob_lastDrawX,    \
            f = (o)->gob_lastDrawY;                                                                                    \
        object_apply_depth_scale(o);                                                                                   \
        *(x) = (o)->gob_xpos;                                                                                          \
        *(y) = (o)->gob_ypos;                                                                                          \
        (o)->gob_xpos = a;                                                                                             \
        (o)->gob_ypos = b;                                                                                             \
        (o)->gob_xScale = c;                                                                                           \
        (o)->gob_yScale = d;                                                                                           \
        (o)->gob_lastDrawX = e;                                                                                        \
        (o)->gob_lastDrawY = f;                                                                                        \
    } while (0)
#define ORDER(a, b, c, span, selector, inclusive)                                                                      \
    do {                                                                                                               \
        if ((inclusive ? (a) <= (b) : (a) < (b)) && (inclusive ? (b) <= (c) : (b) < (c))) {                            \
            selector = 1;                                                                                              \
            span = (c) - (a);                                                                                          \
        } else if ((a) <= (c) && (c) <= (b)) {                                                                         \
            selector = 2;                                                                                              \
            span = (b) - (a);                                                                                          \
        } else if ((b) <= (a) && (a) <= (c)) {                                                                         \
            selector = 3;                                                                                              \
            span = (c) - (b);                                                                                          \
        } else if ((b) <= (c) && (c) <= (a)) {                                                                         \
            selector = 4;                                                                                              \
            span = (a) - (b);                                                                                          \
        } else if ((c) <= (a) && (a) <= (b)) {                                                                         \
            selector = 5;                                                                                              \
            span = (b) - (c);                                                                                          \
        } else {                                                                                                       \
            selector = 6;                                                                                              \
            span = (a) - (c);                                                                                          \
        }                                                                                                              \
    } while (0)
static inline int project(int p, int c, int s) {
    return ((p - c) >> 8) * s + c;
}
extern "C" void graphics_drawing_primary(GXObject *firstTarget, GXObject *secondTarget, GXObject *thirdTarget) {
    int x1, y1, x2, y2, x3, y3, xspan, yspan, xorder, yorder;
    int axis, reciprocal, scale, i, left, right, top, bottom, delta, divisor;
    [[maybe_unused]] const int viewport = 0x1400000, xspace = 0xc00000;
    gObject233CameraDepthScale = 0x10000;
    sample(firstTarget, &x1, &y1);
    x2 = x1;
    y2 = y1;
    if (secondTarget)
        sample(secondTarget, &x2, &y2);
    x3 = (x1 + x2) >> 1;
    y3 = (y1 + y2) >> 1;
    if (thirdTarget)
        sample(thirdTarget, &x3, &y3);
    ORDER(x1, x2, x3, xspan, xorder, 0);
    ORDER(y1, y2, y3, yspan, yorder, 1);
    int xzoom = xspan / 192, yzoom = yspan / 112;
    if (xzoom > yzoom) {
        axis = 1;
        gObject233CameraDepthScale = xzoom;
    } else {
        axis = 2;
        gObject233CameraDepthScale = yzoom;
    }
    if (gObject233CameraDepthScale < 0x10000)
        axis = 0;
    if (gObject233CameraDepthScale > static_cast<unsigned int>(gCameraMaximumDepthScale))
        gObject233CameraDepthScale = gCameraMaximumDepthScale;
    else if (gObject233CameraDepthScale < static_cast<unsigned int>(gCameraMinimumDepthScale))
        gObject233CameraDepthScale = gCameraMinimumDepthScale;
    unsigned int *entry = gObject233CameraDepthScaleHistory;
    i = 15;
    do {
        *entry = entry[1];
        ++entry;
    } while (--i);
    gObject233CameraDepthScaleHistory[15] = gObject233CameraDepthScale;
    gObject233CameraDepthScale = 0;
    for (i = 0; i < 16; i++)
        gObject233CameraDepthScale += gObject233CameraDepthScaleHistory[i];
    gObject233CameraDepthScale >>= 4;
    int x1b, y1b, x2b, y2b, x3b, y3b;
    sample(firstTarget, &x1b, &y1b);
    x2b = x1b;
    y2b = y1b;
    if (secondTarget)
        sample(secondTarget, &x2b, &y2b);
    x3b = (x1b + x2b) >> 1;
    y3b = (y1b + y2b) >> 1;
    if (thirdTarget)
        sample(thirdTarget, &x3b, &y3b);
    if ((static_cast<unsigned int>(gCameraMinimumDepthScale) < gObject233CameraDepthScale ||
         gCameraMinimumDepthScale == gCameraMaximumDepthScale) &&
        axis == 1) {
        switch (xorder) {
        case 1:
        case 2:
            gCameraXPosition = x1b - 0x400000;
            break;
        case 3:
            if (x3b - x2b > 0xc00000 && x1b - x2b > 0xc00000)
                gCameraXPosition = x1b - 0xc00000 - 0x400000;
            else
                gCameraXPosition = x2b - 0x400000;
            break;
        case 4:
        case 6:
            gCameraXPosition = x1b - 0xc00000 - 0x400000;
            break;
        case 5:
            if (x2b - x3b > 0xc00000 && x1b - x3b > 0xc00000)
                gCameraXPosition = x1b - 0xc00000 - 0x400000;
            else
                gCameraXPosition = x3b - 0x400000;
            break;
        }
        camera_center_y_on_ordered_targets(y1b, y2b, y3b, yorder);
    } else if ((static_cast<unsigned int>(gCameraMinimumDepthScale) < gObject233CameraDepthScale ||
                gCameraMinimumDepthScale == gCameraMaximumDepthScale) &&
               axis == 2) {
        switch (yorder) {
        case 1:
        case 2:
            gCameraYPosition = y1b - 0x400000;
            break;
        case 3:
            if (y3b - y2b > 0x700000 && y1b - y2b > 0x700000)
                gCameraYPosition = y1b - 0x700000 - 0x400000;
            else
                gCameraYPosition = y2b - 0x400000;
            break;
        case 4:
        case 6:
            gCameraYPosition = y1b - 0x700000 - 0x400000;
            break;
        case 5:
            if (y2b - y3b > 0x700000 && y1b - y3b > 0x700000)
                gCameraYPosition = y1b - 0x700000 - 0x400000;
            else
                gCameraYPosition = y3b - 0x400000;
            break;
        }
        camera_center_x_on_ordered_targets(x1b, x2b, x3b, xorder);
    } else {
        camera_center_x_on_ordered_targets(x1b, x2b, x3b, xorder);
        camera_center_y_on_ordered_targets(y1b, y2b, y3b, yorder);
    }
    reciprocal = gObject233CameraDepthScale > 16 ? 0x10000000 / (gObject233CameraDepthScale >> 4) : 0x10000000;
    scale = reciprocal >> 8;
    left = project(0x1200000, gCameraDepthScaleOriginX, scale);
    right = project(0x5400000, gCameraDepthScaleOriginX, scale) - viewport;
    top = project(0xa00000, gCameraDepthScaleOriginY, scale);
    bottom = project(0x2800000, gCameraDepthScaleOriginY, scale) - 0xf00000;
    if (gCameraXPosition < left || gCameraZoomTransitionMode == 0x69)
        gCameraXPosition = left;
    if (gCameraXPosition > right || gCameraZoomTransitionMode == 0x6a)
        gCameraXPosition = right;
    if (gCameraYPosition < top)
        gCameraYPosition = top;
    else if (gCameraYPosition > bottom)
        gCameraYPosition = bottom;
    gCameraDepthScaleOriginX = camera_project_depth_scaled_x(gCameraXPosition + (viewport >> 1), reciprocal);
    gCameraDepthScaleOriginY = camera_project_depth_scaled_y(gCameraYPosition + 0x780000, reciprocal);
    for (i = 0; i < 15; i++) {
        cameraXHistory[i] = cameraXHistory[i + 1];
        cameraYHistory[i] = cameraYHistory[i + 1];
    }
    cameraXHistory[15] = gCameraDepthScaleOriginX;
    cameraYHistory[15] = gCameraDepthScaleOriginY;
    gCameraDepthScaleOriginX = 0;
    gCameraDepthScaleOriginY = 0;
    for (i = 0; i < 16; i++) {
        gCameraDepthScaleOriginX += cameraXHistory[i];
        gCameraDepthScaleOriginY += cameraYHistory[i];
    }
    gCameraDepthScaleOriginX >>= 4;
    gCameraDepthScaleOriginY >>= 4;
    gCameraXPosition = gCameraDepthScaleOriginX - (viewport >> 1);
    gCameraYPosition = gCameraDepthScaleOriginY - 0x780000;
    left = project(0x1600000, gCameraDepthScaleOriginX, scale);
    right = project(0x5000000, gCameraDepthScaleOriginX, scale);
    if (left >= gCameraXPosition && left < gCameraXPosition + viewport) {
        gCameraWorldOffsetX = 0x1600000 - left;
    } else if (right >= gCameraXPosition && right < gCameraXPosition + viewport) {
        gCameraWorldOffsetX = 0x3200000 - right;
    } else {
        delta = gCameraXPosition - left;
        divisor = (right - gCameraXPosition + delta - viewport) >> 16;
        if (divisor)
            delta /= divisor;
        gCameraWorldOffsetX = delta >> 8;
        int offset = gCameraWorldOffsetX << 15;
        gCameraWorldOffsetX = offset;
        gCameraWorldOffsetX = offset + 0x1600000;
        gCameraWorldOffsetX = offset + 0x1600000 - gCameraXPosition;
    }
    top = project(0xa00000, gCameraDepthScaleOriginY, scale);
    bottom = project(0x2400000, gCameraDepthScaleOriginY, scale);
    if (bottom >= gCameraYPosition && bottom < gCameraYPosition + 0xf00000) {
        gCameraWorldOffsetY = 0x2400000 - bottom;
    } else {
        delta = gCameraYPosition - top;
        divisor = (delta - gCameraYPosition + bottom - 0xf00000) >> 16;
        if (divisor)
            delta /= divisor;
        gCameraWorldOffsetY = delta >> 8;
        gCameraWorldOffsetY =
            (gCameraWorldOffsetY = (gCameraWorldOffsetY = ((gCameraWorldOffsetY * 5) << 12)) + 0x1000000) -
            gCameraYPosition;
    }
    gCameraXPosition += gCameraWorldOffsetX;
    gCameraYPosition += gCameraWorldOffsetY;
    if (gCameraXPosition < 0x1000000)
        gCameraXPosition = 0x1000000;
    else if (gCameraXPosition > 0x2400000)
        gCameraXPosition = 0x2400000;
    if (gCameraYPosition < 0x1000000)
        gCameraYPosition = 0x1000000;
    else if (gCameraYPosition > 0x1800000)
        gCameraYPosition = 0x1800000;
    gObject231VisibleLeftBound = gCameraXPosition;
    gObject231VisibleRightBound = gCameraXPosition + viewport;
    gObject231VisibleTopBound = gCameraYPosition;
    gObject231VisibleBottomBound = gCameraYPosition + 0xf00000;
}
