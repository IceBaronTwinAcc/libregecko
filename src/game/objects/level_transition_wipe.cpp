#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"

// --- level_transition_wipe_do_it_section ---
extern "C" {
extern "C" void level_transition_wipe_do_it() {}
}

// --- level_transition_wipe_draw_section ---
extern "C" {

void GOB_DisplayObjectAtPos(GXObject *gob, int group, int frame, int x, int y);
void input_restore_saved_bindings(void);
void level_transition_wipe_draw(GXObject *gob) {
    int frame;
    frame = gob->gob_work0 == 3 ? gob->gob_work3 >> 16 : 0;
    GOB_DisplayObjectAtPos(gob, 0, frame, gob->gob_xpos, gob->gob_ypos);
    if (gob->gob_work1 != 0x140) {
        gob->gob_work1 += 4;
        if (gob->gob_work1 > 0x140)
            gob->gob_work1 = 0x140;
        gob->gob_xScale = 0x1400000 / gob->gob_work1 & ~0x3f;
    }
    if (gob->gob_work2 != 0x140) {
        gob->gob_work2 += 4;
        if (gob->gob_work2 > 0x140)
            gob->gob_work2 = 0x140;
        gob->gob_yScale = 0x1400000 / gob->gob_work2 & ~0x3f;
    }
    if (gob->gob_work0 == 3) {
        if (gob->gob_work4 == 1) {
            if ((gob->gob_work3 & ~0xffff) < 0x10000)
                gob->gob_work3 += 0x2000;
            else {
                gLevelFlowControllerState = 2;
                gGameLevelFlowState = -1;
                input_restore_saved_bindings();
            }
        }
        if (gob->gob_work0 == 3 && gob->gob_work1 == 0x140 && gob->gob_work2 == 0x140 && gob->gob_work4 == 0 &&
            ((gob->gob_work3 += 0x2000) & ~0xffff) == 0x40000) {
            gob->gob_work3 = 0;
            gob->gob_work4 = 1;
        }
    }
}
}

// --- level_transition_wipe_init_section ---
extern "C" {

void level_transition_wipe_init(GXObject *gob) {
    gLevelTransitionRequested = 1;
    gob->gob_work1 = 0x40;
    gob->gob_work2 = 0x40;
    gob->gob_currentFrameIndex = 0;
    gob->gob_xScale = 0x50000;
    gob->gob_yScale = 0x50000;
    gob->gob_work3 = 0;
    gob->gob_xpos = 0x9f0000;
    gob->gob_ypos = 0x5b0000;
    gob->gob_work4 = 0;
}
}
