#include "gex/types.h"

#include "gex/engine/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"

extern "C" {

u32 gObject233WorldRowCoordinates[8];
u32 gObject233WorldColumnCoordinates[8];
}
extern "C" void object_233_init(void) {
    gCameraDepthScaleOriginX = 0x03300000;
    u32 y = gCameraYPosition;
    u32 x = gCameraXPosition;
    x -= 0x03300000;
    y -= 0x01900000;
    x &= 0xffffff00;
    y &= 0xffffff00;
    gCameraDepthScaleOriginY = 0x01900000;
    int index;
    for (index = 0; index < 8; ++index)
        gObject233CameraDepthScaleHistory[index] = 0x10000;
    u32 rowValue = y + 0x01900000;
    for (index = 0; index < 8; ++index)
        gObject233WorldRowCoordinates[index] = rowValue;
    u32 columnValue = x + 0x03300000;
    for (index = 0; index < 8; ++index)
        gObject233WorldColumnCoordinates[index] = columnValue;
    gObject233CameraDepthScale = 0x10000;
}
