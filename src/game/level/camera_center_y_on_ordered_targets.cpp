#include "gex/game/level_api.h"
extern "C" {
void camera_center_y_on_ordered_targets(int y1, int y2, int y3, unsigned int order) {
    switch (order) {
    case 1:
        gCameraYPosition = y1 - (((y1 - y3) + 0xf00000) >> 1);
        return;
    case 2:
        gCameraYPosition = y1 - (((y1 - y2) + 0xf00000) >> 1);
        return;
    case 3:
        gCameraYPosition = y2 - (((y2 - y3) + 0xf00000) >> 1);
        return;
    case 4:
        gCameraYPosition = y2 - (((y2 - y1) + 0xf00000) >> 1);
        return;
    case 5:
        gCameraYPosition = y3 - (((y3 - y2) + 0xf00000) >> 1);
        return;
    case 6:
        gCameraYPosition = y3 - (((y3 - y1) + 0xf00000) >> 1);
    }
}
}
