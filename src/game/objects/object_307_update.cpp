#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
extern "C" {

extern int gObject307FadePhase;
void GFX_Fade(int mode, int from, int to, int a, int b, int c, int d);
void object_307_update(GXObject *gob) {
    int fadeLevel;
    [[maybe_unused]] int fade;
    int viewportWidth = 0x1400000;
    if (gob->gob_work1 && (gob->gob_xpos < gCameraXPosition || gob->gob_xpos > gCameraXPosition + viewportWidth ||
                           gob->gob_ypos < gCameraYPosition || gob->gob_ypos > gCameraYPosition + 0xf00000))
        gObject307VisibleObjectCount--;
    else if (!gob->gob_work1 && gob->gob_xpos >= gCameraXPosition &&
             gob->gob_xpos <= gCameraXPosition + viewportWidth && gob->gob_ypos >= gCameraYPosition &&
             gob->gob_ypos <= gCameraYPosition + 0xf00000)
        gObject307VisibleObjectCount++;
    if (gObject307FadeController == gob && !gObjectPalWaitFadeStateFlag && !gObject307FadeSuppressed) {
        fadeLevel = 0xff - (gObject307VisibleObjectCount << 7 > 0 ? gObject307VisibleObjectCount << 7 : 0);
        fadeLevel = fadeLevel > 0 ? fadeLevel : 0;
        if (!gObject307FadePhase) {
            GFX_Fade(0x12, 0xff - fadeLevel, 0xff, 0, 0xff, 0, 0xff);
            gObject307FadePhase = 1;
        } else {
            GFX_Fade(0x12, 0, 0xff, 0, 0xff, 0, 0xff);
            gObject307FadePhase = 0;
        }
    }
    if (gob->gob_xpos >= gCameraXPosition && gob->gob_xpos <= gCameraXPosition + viewportWidth &&
        gob->gob_ypos >= gCameraYPosition && gob->gob_ypos <= gCameraYPosition + 0xf00000)
        gob->gob_work1 = 1;
    else
        gob->gob_work1 = 0;
}
}