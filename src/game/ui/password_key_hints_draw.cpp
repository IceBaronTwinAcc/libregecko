#include "gex/game/globals.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {
void MainMenuButtonDraw(GXObject *gob);

void PasswordKeyHintsDraw(GXObject *gob) {
    gob->set_work_ptr_slot(1, STRING_Up_Down);
    gob->gob_xpos = 0x1e0000;
    gob->gob_ypos = 0x780000;
    MainMenuButtonDraw(gob);
    gob->set_work_ptr_slot(1, STRING_Enter_Password);
    gob->gob_xpos = 0x820000;
    gob->gob_ypos = 0x780000;
    MainMenuButtonDraw(gob);
    gob->set_work_ptr_slot(1, STRING_Enter);
    gob->gob_xpos = 0x1e0000;
    gob->gob_ypos = 0x910000;
    MainMenuButtonDraw(gob);
    gob->set_work_ptr_slot(1, STRING_Use_Password);
    gob->gob_xpos = 0x820000;
    gob->gob_ypos = 0x910000;
    MainMenuButtonDraw(gob);
    gob->set_work_ptr_slot(1, STRING_Esc);
    gob->gob_xpos = 0x1e0000;
    gob->gob_ypos = 0xaa0000;
    MainMenuButtonDraw(gob);
    gob->set_work_ptr_slot(1, STRING_Cancel);
    gob->gob_xpos = 0x820000;
    gob->gob_ypos = 0xaa0000;
    MainMenuButtonDraw(gob);
}
}
