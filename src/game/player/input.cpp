#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/input_record.h"
#include "gex/game/read_actions.inc"
#include "gex/platform/timer.h"
#include "gex/platform/video.h"
#include "gex/platform/fs.h"

// --- input_clear_controller_playback_state ---
extern "C" {
void input_clear_controller_playback_state(int controllerIndex) {
    gInputRecords[controllerIndex].playback.playing = 0;
    return;
}
}

// --- input_first_pressed_button_index ---
extern "C" int time_set_event_inner(unsigned int buttonMask) {
    int bitIndex = 0;
    while ((buttonMask & 1) == 0) {
        ++bitIndex;
        buttonMask >>= 1;
    }
    return bitIndex;
}

// --- input_get_active_keys ---

// --- input_map_button_bits_to_actions ---
void decl_fn_0(void);
void decl_fn_1(void);
void decl_fn_2(void);
void decl_fn_3(void);
void decl_fn_4(void);
void decl_fn_5(void);
void decl_fn_6(void);
void decl_fn_7(void);
void decl_fn_8(void);
extern "C" {
extern unsigned int gInputActionButtonMasks[];
void input_map_button_bits_to_actions(unsigned int buttons, unsigned char *map, unsigned char *out) {
    unsigned int buttonsAlias = buttons;
    unsigned char *mapAlias = map;
    unsigned char *outAlias = out;
    int i;
    for (i = 0; gInputActionButtonMasks[i] != 0xffffffff; i++)
        outAlias[mapAlias[i]] = (gInputActionButtonMasks[i] & buttonsAlias) != 0;
}
}

// --- input_pump_while_game_frozen ---
extern "C" {
extern int INPUT_GetActiveKeys();

void input_pump_while_game_frozen(void) {
    if (gGraphicsRedrawRequested == 2) {
        gGameGameStateFlagSlot3 = 0;
        // Keep Windows messages moving while gameplay waits to resume or shut down.
        while (gGraphicsRedrawRequested) {
            if (gGameMainLoopState)
                break;
            gex_wait_for_input(100);
            INPUT_GetActiveKeys();
        }
        gGameGameStateFlagSlot3 = 1;
    }
}
}

// --- input_restore_saved_bindings ---
extern "C" {
extern "C" {
extern unsigned char gPlayerDefaultActionButtonBindings[];
}

extern "C" void input_restore_saved_bindings() {
    gInputActionButtonBindings[4] = gPlayerDefaultActionButtonBindings[0];
    gInputActionButtonBindings[5] = gPlayerDefaultActionButtonBindings[1];
    gInputActionButtonBindings[6] = gPlayerDefaultActionButtonBindings[2];
    gInputActionButtonBindings[8] = gPlayerDefaultActionButtonBindings[3];
    gInputActionButtonBindings[9] = gPlayerDefaultActionButtonBindings[4];
    gInputActionButtonBindings[12] = gPlayerDefaultActionButtonBindings[5];
    gInputActionButtonBindings[13] = gPlayerDefaultActionButtonBindings[6];
    gInputActionButtonBindings[14] = gPlayerDefaultActionButtonBindings[7];
}
}

// --- input_save_bindings_and_set_defaults ---
extern "C" {
extern unsigned char gPlayerDefaultActionButtonBindings[8];
void input_save_bindings_and_set_defaults(void) {
    gPlayerDefaultActionButtonBindings[0] = gInputActionButtonBindings[4];
    gPlayerDefaultActionButtonBindings[1] = gInputActionButtonBindings[5];
    gPlayerDefaultActionButtonBindings[2] = gInputActionButtonBindings[6];
    gInputActionButtonBindings[4] = 4;
    gInputActionButtonBindings[5] = 5;
    gPlayerDefaultActionButtonBindings[3] = gInputActionButtonBindings[8];
    gPlayerDefaultActionButtonBindings[4] = gInputActionButtonBindings[9];
    gInputActionButtonBindings[6] = 6;
    gInputActionButtonBindings[8] = 8;
    gInputActionButtonBindings[9] = 9;
    gPlayerDefaultActionButtonBindings[5] = gInputActionButtonBindings[12];
    gPlayerDefaultActionButtonBindings[6] = gInputActionButtonBindings[13];
    gInputActionButtonBindings[12] = 12;
    gInputActionButtonBindings[13] = 13;
    gPlayerDefaultActionButtonBindings[7] = gInputActionButtonBindings[14];
    gInputActionButtonBindings[14] = 14;
}
}
