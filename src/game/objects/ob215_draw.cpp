#include "gex/game/object.h"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include "gex/engine/render_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"

extern "C" {
int TXT_PixelLength(char *);

extern unsigned int gArchiveStartupAssetOffsets[23];
}
extern "C" void floating_score_text_draw(GXObject *gob) {
    unsigned int textColor;
    int value;
    char text[16];
    textColor = gArchiveStartupAssetOffsets[gob->gob_work2];
    if (textColor == 0) {
        GOB_Remove(reinterpret_cast<GXObject *>(gob));
        return;
    }
    value = gob->gob_work0;
    const bool extraLife = value < 0;
    if (extraLife && value != INT_MIN)
        value = -value;
    const int size = std::snprintf(text, sizeof(text), extraLife ? "%dUP" : "%d", value);
    if (size < 0 || size >= static_cast<int>(sizeof(text))) {
        std::fputs("GEX floating score formatting failed\n", stderr);
        std::abort();
    }
    if (gob->gob_work1 == 0) {
        gob->gob_work1 = TXT_PixelLength(text) >> 2;
    }
    GOB_PhysicsStepY(gob);
    gObjectFloatingScoreTextMotionAnchor = reinterpret_cast<int *>(gob);
    TXT_DrawPrintP(gob->gob_xpos - gob->gob_work1 - gCameraXPosition, gob->gob_ypos - gCameraYPosition, text,
                   static_cast<int>(textColor));
    gObjectFloatingScoreTextMotionAnchor = 0;
    value = gob->gob_work3 - 1;
    gob->gob_work3 = value;
    if (value <= 0) {
        gob->gob_work3 = 2;
        gob->gob_work2++;
    }
}