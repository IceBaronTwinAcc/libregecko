#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_record.h"

// --- gxinp_init_pads ---
extern "C" {
void InitControllers(int, InputRecord *);
extern void *gPlayerInputDeviceStatePointer;
void GXINP_InitPads() {
    gPlayerInputDeviceStatePointer = gInputControllerRecordBuffers;
    InitControllers(2, gInputControllerRecordBuffers);
}
}

// --- gxinp_read_pads ---
extern "C" {
unsigned int read_controller_state(int);
void input_map_button_bits_to_actions(unsigned int, unsigned char *, unsigned char *);
unsigned int FilterInputForJustOn(int, unsigned int);
extern int gInputSecondaryButtonState;

void GXINP_ReadPads(void) {
    unsigned int keyInput;

    keyInput = read_controller_state(0);
    gInputActionBits = keyInput;
    input_map_button_bits_to_actions(keyInput, gInputActionButtonBindings,
                                     reinterpret_cast<unsigned char *>(&gInputControllers));
    *(int *)(reinterpret_cast<unsigned char *>(&gInputControllers) + 0x20) =
        kInputActionIndexByKeyInput[keyInput & 0xf];
    keyInput = FilterInputForJustOn(0, keyInput);
    input_map_button_bits_to_actions(keyInput, gInputActionButtonBindings,
                                     reinterpret_cast<unsigned char *>(&gInputControllers) + 0x0f);
    gInputSecondaryButtonState = reinterpret_cast<unsigned char *>(&gInputControllers)[0x05];
}
}
