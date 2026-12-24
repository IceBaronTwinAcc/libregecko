#include "gex/game/globals.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/ui_api.h"
#include "gex/engine/unaligned.h"

// --- menu_advance_random_generators ---
extern "C" {

extern "C" void menu_advance_random_generators(void) {
    UTL_ReallyRandom32();
    UTL_ReallyRandom(100);
}
}

// --- menu_advance_text_wave_phase ---
extern "C" {

void menu_advance_text_wave_phase(unsigned phaseIncrement) {
    unsigned current = (unsigned)gMenuMainTextWavePhase;
    unsigned delta = (unsigned)phaseIncrement;
    if (current != 0xffffffffu) {
        unsigned result = current + delta;
        gMenuMainTextWavePhase = result & 0x7fffffffu;
    }
}
}

// --- menu_apply_button_remap ---
extern "C" {

extern unsigned char gMenuButtonRemapTable[];
extern unsigned char gMenuButtonRemapTableEnd[];
void menu_apply_button_remap(void) {
    unsigned char *mappingEntry = gMenuButtonRemapTable;
    do {
        unsigned int selector = gex::load_native_u32(mappingEntry - 4);
        const auto action = static_cast<unsigned char>(gex::load_native_u32(mappingEntry));
        int value;
        switch (selector) {
        default:
            value = 9;
            break;
        case 0x0e:
            value = 6;
            break;
        case 0x10:
            value = 5;
            break;
        case 0x12:
            value = 8;
            break;
        case 0x0c:
            value = 4;
            break;
        case 0x70:
            value = 4;
            break;
        }
        if (action == 4)
            gInputActionButtonBindings[4] = value;
        else if (action == 5)
            gInputActionButtonBindings[5] = value;
        else if (action == 6)
            gInputActionButtonBindings[6] = value;
        else if (action == 8)
            gInputActionButtonBindings[8] = value;
        else if (action == 9)
            gInputActionButtonBindings[9] = value;
        else if (action == 12)
            gInputActionButtonBindings[12] = value;
        else if (action == 13)
            gInputActionButtonBindings[13] = value;
        else if (action == 14)
            gInputActionButtonBindings[14] = value;
        mappingEntry += 12;
    } while (mappingEntry < gMenuButtonRemapTableEnd);
}
}

// --- menu_assign_button_name ---
extern "C" {
extern char gMenuButtonNameStrings[];

extern int gMenuButtonActionIndices[];

extern char gMenuButtonRemapDebugText[];
extern char gMenuButtonLookupFailureText[];
extern char gMenuButtonDuplicateNameErrorText[];
int strcmp(const char *, const char *);
GXObject *GOB_FindWithWork0(int type, int work0);
void menu_assign_button_name(int buttonIndex, char *buttonName) {
    GXObject *gob;
    GXObject *other;
    char *previousName;
    int i;
    int j;
    int displacedIndex;
    gob = GOB_FindWithWork0(0x7b, buttonIndex);
    previousName = gob->work_ptr_slot<char>(1);
    assert_fail(gMenuButtonRemapDebugText, buttonIndex, previousName, buttonName);
    assert_fail(gMenuButtonLookupFailureText, gob);
    if (strcmp(previousName, buttonName)) {
        gob->set_work_ptr_slot(1, buttonName);
        for (i = 0; i < 8; i++)
            if (gMenuButtonAssignmentTable[i].key == buttonIndex)
                break;
        for (j = 0; j < 8; j++)
            if (!strcmp(gMenuButtonNameStrings + j * 12, buttonName))
                break;
        if (gMenuButtonAssignmentTable[j].key != -1) {
            other = GOB_FindWithWork0(0x7b, gMenuButtonAssignmentTable[j].key);
            assert_fail(gMenuButtonDuplicateNameErrorText, other->work_ptr_slot<char>(1));
            other->set_work_ptr_slot(1, previousName);
        }
        displacedIndex = gMenuButtonAssignmentTable[j].key;
        gMenuButtonAssignmentTable[j].key = gMenuButtonAssignmentTable[i].key;
        gMenuButtonAssignmentTable[i].key = displacedIndex;
    }
}
}

// --- menu_draw_sliding_decoration ---
extern "C" {

void menu_draw_sliding_decoration(GXObject *gob) {
    int x;
    int y;
    int frame;
    int lastX;
    int lastY;

    x = gob->gob_xpos;
    y = gob->gob_ypos;
    lastX = gob->gob_lastDrawX;
    lastY = gob->gob_lastDrawY;
    frame = gob->gob_currentFrameIndex;
    gob->gob_lastDrawX = gob->gob_work4 + gob->gob_yVel * 2;
    gob->gob_xpos = gob->gob_work4 + gob->gob_yVel;
    gob->gob_lastDrawY = gob->gob_ypos = gob->gob_work2;
    gob->gob_currentFrameIndex = 3;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    if (gob->gob_yVel <= 0) {
        if (gLevelMapDecorationScrollPosition) {
            if (gLevelMapDecorationScrollPosition <= 0x20000) {
                gob->gob_lastDrawX = gob->gob_xpos = gob->gob_work4 - 0xc0000;
                gob->gob_lastDrawY = gob->gob_ypos = gob->gob_work2 - 0x940000;
                gob->gob_currentFrameIndex = 6;
                GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
            }
            gLevelMapDecorationScrollPosition -= 0x8000;
        }
    } else {
        gob->gob_yVel >>= 2;
        gob->gob_xpos = x;
        gob->gob_ypos = y;
        gob->gob_lastDrawX = lastX;
        gob->gob_lastDrawY = lastY;
        gob->gob_currentFrameIndex = frame;
    }
}
}

// --- menu_select_item_and_reset_text_wave ---
extern "C" {
extern "C" GXObject *GOB_FindWithWork0(int, int);

extern "C" void menu_select_item_and_reset_text_wave(GXObject *menuObject, int itemIndex) {
    GXObject *button = GOB_FindWithWork0(0x7b, menuObject->gob_work4);
    button->gob_currentFrameIndex = -1;
    if (button->gob_work4 > 0) {
        button = GOB_FindWithWork0(0x7b, button->gob_work4);
        button->gob_currentFrameIndex = -1;
        if (menuObject->gob_work4 == 0xc) {
            button = GOB_FindWithWork0(0x7b, 0x19);
            button->gob_currentFrameIndex = -1;
        }
    }
    button = GOB_FindWithWork0(0x7b, itemIndex);
    menuObject->gob_work2 = button->gob_work2;
    menuObject->gob_work3 = button->gob_work3;
    int32_t frame = button->gob_work4;
    menuObject->gob_work5 = button->gob_work5;
    int32_t buttonY = button->gob_ypos;
    button->gob_currentFrameIndex = 0;
    if ((int)frame > 0) {
        button = GOB_FindWithWork0(0x7b, (int)frame);
        button->gob_currentFrameIndex = 0;
        if (itemIndex == 0xc) {
            button = GOB_FindWithWork0(0x7b, 0x19);
            button->gob_currentFrameIndex = 0;
        }
    }
    menuObject->gob_work4 = itemIndex;
    button = GOB_FindWithWork0(0x7b, 0x16);
    if (itemIndex == 0xc)
        buttonY = buttonY - 0x60000;
    button->gob_ypos = buttonY;
    gMenuMainTextWavePhase = 0;
}
}

// --- menu_update_item_and_query_links ---
extern "C" {
GXObject *GOB_FindWithWork0(int, int);

int menu_update_item_and_query_links(int itemFrame, unsigned int operationFlags) {
    GXObject *object = GOB_FindWithWork0(0x7b, itemFrame);
    if (operationFlags & 1)
        object->gob_work7 &= ~1;
    if (operationFlags & 2)
        object->gob_currentFrameIndex = 0;
    if (operationFlags & 4)
        object->gob_currentFrameIndex = -1;
    if (operationFlags & 8)
        gMenuMainTextWavePhase = 0;
    if (operationFlags & 0x10)
        return object->gob_work2;
    if (operationFlags & 0x20)
        return object->gob_work3;
    return 0;
}
}
