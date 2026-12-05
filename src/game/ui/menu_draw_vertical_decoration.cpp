#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

GXObject *GOB_FindWithWork0(int type, int work0);
int menu_update_item_and_query_links(int a, unsigned int b);

void menu_draw_vertical_decoration(GXObject *gob) {
    unsigned int pixc;
    int x;
    int y;
    int lastX;
    int lastY;
    int frame;
    GXObject *button;
    pixc = gob->gob_rect;
    x = gob->gob_xpos;
    y = gob->gob_ypos;
    lastX = gob->gob_lastDrawX;
    lastY = gob->gob_lastDrawY;
    frame = gob->gob_currentFrameIndex;
    gob->gob_lastDrawY = gob->gob_ypos = gob->gob_work1;
    gob->gob_lastDrawX = gob->gob_xpos = 0x7d0000;
    gob->gob_currentFrameIndex = 4;
    if (gob->gob_work1 > 0x550000) {
        gob->gob_ypos = gob->gob_work1 -= 0x80000;
    } else {
        button = GOB_FindWithWork0(0x7b, 1);
        if (!gLevelMapDecorationEnabled) {
            gLevelMapDecorationEnabled = 1;
            button->gob_work7 &= ~1;
            button->gob_currentFrameIndex = 0;
            menu_update_item_and_query_links(1, 8);
            gob->gob_work6 = 1;
            button = GOB_FindWithWork0(0x7b, 2);
            button->gob_work7 &= ~1;
            button->gob_currentFrameIndex = -1;
            button = GOB_FindWithWork0(0x7b, 3);
            button->gob_work7 &= ~1;
            button->gob_currentFrameIndex = -1;
        }
    }
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    gob->gob_xpos = x;
    gob->gob_ypos = y;
    gob->gob_lastDrawX = lastX;
    gob->gob_lastDrawY = lastY;
    gob->gob_currentFrameIndex = frame;
    gob->gob_rect = pixc;
}
}
