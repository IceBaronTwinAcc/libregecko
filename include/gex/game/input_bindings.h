#ifndef GEX_GAME_INPUT_BINDINGS_H
#define GEX_GAME_INPUT_BINDINGS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum GexInputDevice {
    GEX_INPUT_DEVICE_KEYBOARD = 0,
    GEX_INPUT_DEVICE_CONTROLLER = 1,
};

enum GexControllerProfile {
    GEX_CONTROLLER_SHARED = 0,
    GEX_CONTROLLER_WII_NUNCHUK,
    GEX_CONTROLLER_GAMECUBE,
    GEX_CONTROLLER_WII_CLASSIC,
    GEX_CONTROLLER_PROFILE_COUNT,
};

enum GexBindAction {
    /* Gameplay actions (0..8) */
    GEX_BIND_UP = 0,
    GEX_BIND_DOWN = 1,
    GEX_BIND_LEFT = 2,
    GEX_BIND_RIGHT = 3,
    GEX_BIND_JUMP = 4,
    GEX_BIND_WHIP = 5,
    GEX_BIND_LASH = 6,
    GEX_BIND_RUN = 7,
    GEX_BIND_PAUSE = 8,
    /* Menu actions (9..14) */
    GEX_BIND_MENU_UP = 9,
    GEX_BIND_MENU_DOWN = 10,
    GEX_BIND_MENU_LEFT = 11,
    GEX_BIND_MENU_RIGHT = 12,
    GEX_BIND_MENU_CONFIRM = 13,
    GEX_BIND_MENU_BACK = 14,
    GEX_BIND_ACTION_COUNT = 15,
};

enum {
    GEX_BIND_GAMEPLAY_COUNT = 9,
    GEX_BIND_MAX_SLOTS = 4,
};

/* Pad button bit values matching gex::PadButton in src/platform/gamepad.h */
enum GexPadBit {
    GEX_PAD_UP = 1u << 0,
    GEX_PAD_DOWN = 1u << 1,
    GEX_PAD_LEFT = 1u << 2,
    GEX_PAD_RIGHT = 1u << 3,
    GEX_PAD_SOUTH = 1u << 4,
    GEX_PAD_WEST = 1u << 5,
    GEX_PAD_EAST = 1u << 6,
    GEX_PAD_NORTH = 1u << 7,
    GEX_PAD_START = 1u << 8,
    GEX_PAD_BACK = 1u << 9,
    GEX_PAD_LB = 1u << 10,
    GEX_PAD_RB = 1u << 11,
    GEX_PAD_LT = 1u << 12,
    GEX_PAD_RT = 1u << 13,
    GEX_PAD_L3 = 1u << 14,
    GEX_PAD_R3 = 1u << 15,
    GEX_PAD_STICK_UP = 1u << 16,
    GEX_PAD_STICK_DOWN = 1u << 17,
    GEX_PAD_STICK_LEFT = 1u << 18,
    GEX_PAD_STICK_RIGHT = 1u << 19,
};

enum GexPadPreset {
    GEX_PAD_PRESET_DEFAULT = 0,
    GEX_PAD_PRESET_CLASSIC_3DO = 1,
    GEX_PAD_PRESET_MODERN = 2,
    GEX_PAD_PRESET_COUNT = 3,
};

enum GexOverlapResolution {
    GEX_OVERLAP_ALLOW = 0,
    GEX_OVERLAP_REPLACE = 1,
    GEX_OVERLAP_SWAP = 2,
};

typedef struct GexInputBindings {
    uint32_t kb[GEX_BIND_ACTION_COUNT][GEX_BIND_MAX_SLOTS];
    uint32_t pad[GEX_BIND_ACTION_COUNT][GEX_BIND_MAX_SLOTS];
    int pad_deadzone;          /* 10..80 percent of full stick deflection, default 30 */
    int pad_stick_as_dpad;     /* 0 = off, 1 = on (default 1) */
    int pad_trigger_threshold; /* 10..90 percent of full trigger pull, default 25 */
} GexInputBindings;

void gex_input_bindings_set_defaults(GexInputBindings *b);
void gex_input_bindings_set_kb_defaults(GexInputBindings *b);
void gex_input_bindings_set_pad_preset(GexInputBindings *b, int preset);
void gex_input_bindings_set_controller_preset(GexInputBindings *b, int profile, int preset);
int gex_input_bindings_detect_controller_preset(const GexInputBindings *b, int profile);
void gex_input_bindings_clamp(GexInputBindings *b);
int gex_input_bindings_detect_pad_preset(const GexInputBindings *b);

int gex_input_bindings_count(const GexInputBindings *b, int device, int action);
int gex_input_bindings_has(const GexInputBindings *b, int device, int action, uint32_t code);
int gex_input_bindings_can_remove(const GexInputBindings *b, int device, int action, int slot);
int gex_input_bindings_remove(GexInputBindings *b, int device, int action, int slot);
int gex_input_bindings_find_overlap(const GexInputBindings *b, int device, int target_action, uint32_t code);
int gex_input_bindings_apply(GexInputBindings *b, int device, int target_action, int slot, uint32_t code,
                             int overlap_mode);

const char *gex_input_action_name(int action);
const char *gex_input_pad_preset_name(int preset);
const char *gex_input_key_name(uint32_t vk);
const char *gex_input_pad_button_name(uint32_t bit);
const char *gex_input_code_name(int device, uint32_t code);

/* Raw capture & live input telemetry for the Controls UI */
void gex_input_capture_begin(int device);
void gex_input_capture_controller(int profile);
int gex_input_capture_controller_profile(void);
void gex_input_capture_cancel(void);
int gex_input_capture_active(void);
int gex_input_capture_device(void);
void gex_input_capture_submit(int device, uint32_t code);
int gex_input_capture_poll(uint32_t *out_code);

void gex_input_set_last_device(int device);
int gex_input_last_device(void);
void gex_input_set_controller_profile(int profile);
int gex_input_controller_profile(void);

void gex_input_set_live_actions(int device, uint32_t action_mask);
uint32_t gex_input_get_live_actions(int device);

void gex_input_set_live_stick(int x, int y);
void gex_input_get_live_stick(int *out_x, int *out_y);

/* Raw delete/clear shortcut signal for Controls UI chip editing */
void gex_input_signal_ui_clear(void);
int gex_input_consume_ui_clear(void);

/* Raw tab-switch shoulder shortcut signal (-1 = prev tab, +1 = next tab) */
void gex_input_signal_ui_tab(int delta);
int gex_input_consume_ui_tab(void);

#ifdef __cplusplus
}
#endif

#endif
