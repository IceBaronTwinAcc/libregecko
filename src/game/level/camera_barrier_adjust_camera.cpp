#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"

extern "C" {

void CameraBarrierAdjustCamera(GXObject *object, int unused, int snap) {
    int x;
    int y;
    int dx;
    int dy;
    int previousDx;
    int previousDy;
    int viewport = 0x1400000;
    x = object->gob_xpos;
    dx = x - gCameraXPosition;
    y = object->gob_ypos;
    dy = y - gCameraYPosition;
    previousDx = x - gCameraBarrierPreviousDeltaX;
    previousDy = y - gCameraBarrierPreviousDeltaY;
    switch (object->gob_work0) {
    case 0:
        if (dy < 0 || dy >= 0xf00000)
            break;
        if (dy >= 0x140000 && dy <= 0xdc0000) {
            if (0 > dx)
                break;
            if (snap ? dx < viewport : (previousDx <= 0 && gCameraBarrierHorizontalCrossing < 0)) {
                dx = previousDx;
                gCameraXPosition = x;
            }
        } else {
            if (0 > dx)
                break;
            if (snap ? dx < viewport : (dx < 0x140000 && gCameraBarrierHorizontalCrossing < 0)) {
                dx = previousDx;
                gCameraXPosition = x;
            }
        }
        break;
    case 1:
        if (dy < 0 || dy >= 0xf00000)
            break;
        if (dy >= 0x140000 && dy <= 0xdc0000) {
            if (dx > viewport)
                break;
            if (snap ? dx >= 0 : (previousDx >= viewport && gCameraBarrierHorizontalCrossing > 0)) {
                gCameraXPosition = x - viewport;
                dx = previousDx;
            }
        } else {
            if (viewport < dx)
                break;
            if (snap ? dx >= 0 : (dx > viewport - 0x140000 && gCameraBarrierHorizontalCrossing > 0)) {
                gCameraXPosition = x - viewport;
                dx = previousDx;
            }
        }
        break;
    case 2:
        if (dx < 0 || dx >= viewport)
            break;
        if (dx >= 0x140000 && dx <= viewport - 0x140000) {
            if (dy < 0)
                break;
            if (snap ? dy < 0xf00000 : (previousDy <= 0 && gCameraBarrierVerticalCrossing < 0)) {
                gCameraYPosition = y;
                dy = previousDy;
            }
        } else {
            if (dy < 0)
                break;
            if (snap ? dy < 0xf00000 : (dy < 0x140000 && gCameraBarrierVerticalCrossing < 0)) {
                gCameraYPosition = y;
                dy = previousDy;
            }
        }
        break;
    case 3:
        if (dx < 0 || dx >= viewport)
            break;
        if (dx >= 0x140000 && dx <= viewport - 0x140000) {
            if (dy > 0xf00000)
                break;
            if (snap ? dy >= 0 : (previousDy >= 0xf00000 && gCameraBarrierVerticalCrossing > 0)) {
                gCameraYPosition = y - 0xf00000;
                dy = previousDy;
            }
        } else {
            if (0xf00000 < dy)
                break;
            if (snap ? dy >= 0 : (dy > 0xdc0000 && gCameraBarrierVerticalCrossing > 0)) {
                gCameraYPosition = y - 0xf00000;
                dy = previousDy;
            }
        }
        break;
    }
    object->gob_work4 = dx;
    object->gob_work5 = dy;
    object->gob_work6 = gCameraXPosition;
    object->gob_work7 = gCameraYPosition;
}
}
