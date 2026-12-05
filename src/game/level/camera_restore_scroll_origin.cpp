#include "gex/game/globals.h"
#include "gex/game/level_api.h"
extern "C" {

extern "C" void camera_restore_scroll_origin() {
    int savedCameraX = gCameraPreviousXPosition;
    int savedCameraY = gLevelCameraStateValue;
    gCameraXPosition = savedCameraX;
    gCameraYPosition = savedCameraY;
    gCameraScrollDeltaX = 0;
    gLevelCameraStateFlag = 0;
}
}
