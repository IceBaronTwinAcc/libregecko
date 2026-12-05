#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/ui_api.h"

extern "C" {

void menu_link_button_animation_entry(GXObject *gob) {
    for (int i = 0; i < 8; ++i) {
        AnimEntry *entry = &gMenuButtonAssignmentTable[i];
        if (entry->key == gob->gob_work0)
            gob->set_work_ptr_slot(1, (char *)entry - 4);
    }
    gInputActionButtonBindings[4] = 4;
    gInputActionButtonBindings[5] = 5;
    gInputActionButtonBindings[6] = 6;
    gInputActionButtonBindings[8] = 8;
    gInputActionButtonBindings[9] = 9;
    gInputActionButtonBindings[12] = 12;
    gInputActionButtonBindings[13] = 13;
    gInputActionButtonBindings[14] = 14;
}
}