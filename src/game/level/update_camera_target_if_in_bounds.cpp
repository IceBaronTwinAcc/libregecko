#include "gex/game/globals.h"
#include "gex/game/object.h"

#include "gex/engine/globals.h"

// --- update_camera_target_if_in_bounds ---
extern "C" {

void UpdateCameraTargetIfInBounds(GXObject *object) {
    int cameraX = gCameraXPosition;
    int cameraY = gCameraYPosition;
    int x = object->gob_xpos - cameraX;
    int y = object->gob_ypos - cameraY;
    if (x >= 0 && x < 0x1400000 && y >= 0 && y < 0xf00000) {
        gObject259CameraScrollOffset = object->gob_work0;
        gCameraPlayerVerticalOffset = object->gob_work1;
    }
}
}
