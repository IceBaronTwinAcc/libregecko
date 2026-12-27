#include "gex/game/input_bindings.h"

#include <cstdio>
#include <cstring>

namespace {

int clamp_int(int v, int lo, int hi) {
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

uint32_t *action_slots(GexInputBindings *b, int device, int action) {
    if (!b || action < 0 || action >= GEX_BIND_ACTION_COUNT)
        return nullptr;
    return (device == GEX_INPUT_DEVICE_CONTROLLER) ? b->pad[action] : b->kb[action];
}

const uint32_t *action_slots_const(const GexInputBindings *b, int device, int action) {
    if (!b || action < 0 || action >= GEX_BIND_ACTION_COUNT)
        return nullptr;
    return (device == GEX_INPUT_DEVICE_CONTROLLER) ? b->pad[action] : b->kb[action];
}

void compact_slots(uint32_t slots[GEX_BIND_MAX_SLOTS]) {
    uint32_t out[GEX_BIND_MAX_SLOTS]{};
    int w = 0;
    for (int i = 0; i < GEX_BIND_MAX_SLOTS; ++i) {
        if (slots[i] == 0)
            continue;
        bool dup = false;
        for (int j = 0; j < w; ++j) {
            if (out[j] == slots[i]) {
                dup = true;
                break;
            }
        }
        if (!dup)
            out[w++] = slots[i];
    }
    std::memcpy(slots, out, sizeof(out));
}

void set_slots(uint32_t slots[GEX_BIND_MAX_SLOTS], uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0) {
    slots[0] = a;
    slots[1] = b;
    slots[2] = c;
    slots[3] = d;
    compact_slots(slots);
}

bool is_menu_action(int action) {
    return action >= GEX_BIND_MENU_UP && action < GEX_BIND_ACTION_COUNT;
}

bool is_valid_pad_bit(uint32_t code) {
    return code != 0 && code <= GEX_PAD_STICK_RIGHT && (code & (code - 1u)) == 0;
}

bool is_valid_key_code(uint32_t code) {
    return code > 0 && code < 256;
}

/* Capture & telemetry state */
bool g_capture_active = false;
int g_capture_device = GEX_INPUT_DEVICE_KEYBOARD;
bool g_capture_ready = false;
uint32_t g_capture_code = 0;
int g_capture_controller_profile = GEX_CONTROLLER_SHARED;
int g_controller_profile = GEX_CONTROLLER_SHARED;

int g_last_device = GEX_INPUT_DEVICE_KEYBOARD;
uint32_t g_live_actions[2] = {0, 0};
int g_live_stick_x = 0;
int g_live_stick_y = 0;
bool g_ui_clear_pending = false;
int g_ui_tab_delta = 0;

} // namespace

extern "C" {

void gex_input_bindings_set_kb_defaults(GexInputBindings *b) {
    if (!b)
        return;
    std::memset(b->kb, 0, sizeof(b->kb));
    /* Gameplay: faithful retail PC defaults */
    set_slots(b->kb[GEX_BIND_UP], 0x26);    /* Up */
    set_slots(b->kb[GEX_BIND_DOWN], 0x28);  /* Down */
    set_slots(b->kb[GEX_BIND_LEFT], 0x25);  /* Left */
    set_slots(b->kb[GEX_BIND_RIGHT], 0x27); /* Right */
    set_slots(b->kb[GEX_BIND_JUMP], 'X');
    set_slots(b->kb[GEX_BIND_WHIP], 'Z');
    set_slots(b->kb[GEX_BIND_LASH], 'C');
    set_slots(b->kb[GEX_BIND_RUN], 'V');
#ifdef __EMSCRIPTEN__
    set_slots(b->kb[GEX_BIND_PAUSE], 0x70); /* F1 */
#else
    set_slots(b->kb[GEX_BIND_PAUSE], 0x1B); /* Esc */
#endif
    /* Menu */
    set_slots(b->kb[GEX_BIND_MENU_UP], 0x26);           /* Up */
    set_slots(b->kb[GEX_BIND_MENU_DOWN], 0x28);         /* Down */
    set_slots(b->kb[GEX_BIND_MENU_LEFT], 0x25);         /* Left */
    set_slots(b->kb[GEX_BIND_MENU_RIGHT], 0x27);        /* Right */
    set_slots(b->kb[GEX_BIND_MENU_CONFIRM], 0x0D, ' '); /* Enter, Space */
    set_slots(b->kb[GEX_BIND_MENU_BACK], 0x1B);         /* Esc */
}

void gex_input_bindings_set_pad_preset(GexInputBindings *b, int preset) {
    if (!b)
        return;
    std::memset(b->pad, 0, sizeof(b->pad));

    set_slots(b->pad[GEX_BIND_UP], GEX_PAD_UP);
    set_slots(b->pad[GEX_BIND_DOWN], GEX_PAD_DOWN);
    set_slots(b->pad[GEX_BIND_LEFT], GEX_PAD_LEFT);
    set_slots(b->pad[GEX_BIND_RIGHT], GEX_PAD_RIGHT);
    set_slots(b->pad[GEX_BIND_PAUSE], GEX_PAD_START);

    switch (preset) {
    case GEX_PAD_PRESET_CLASSIC_3DO:
        /* 3DO/PS1-inspired: A=Jump, B=Whip, X=Lash, Y/RB/RT=Run */
        set_slots(b->pad[GEX_BIND_JUMP], GEX_PAD_SOUTH);
        set_slots(b->pad[GEX_BIND_WHIP], GEX_PAD_EAST);
        set_slots(b->pad[GEX_BIND_LASH], GEX_PAD_WEST, GEX_PAD_LB, GEX_PAD_LT);
        set_slots(b->pad[GEX_BIND_RUN], GEX_PAD_NORTH, GEX_PAD_RB, GEX_PAD_RT);
        break;
    case GEX_PAD_PRESET_MODERN:
        /* Modern platformer: A=Jump, X=Whip, Y=Lash, RB/RT/B=Run */
        set_slots(b->pad[GEX_BIND_JUMP], GEX_PAD_SOUTH);
        set_slots(b->pad[GEX_BIND_WHIP], GEX_PAD_WEST);
        set_slots(b->pad[GEX_BIND_LASH], GEX_PAD_NORTH, GEX_PAD_LB, GEX_PAD_LT);
        set_slots(b->pad[GEX_BIND_RUN], GEX_PAD_RB, GEX_PAD_RT, GEX_PAD_EAST);
        break;
    case GEX_PAD_PRESET_DEFAULT:
    default:
#ifdef GEX_WIIU
        set_slots(b->pad[GEX_BIND_JUMP], GEX_PAD_EAST);
        set_slots(b->pad[GEX_BIND_WHIP], GEX_PAD_NORTH);
        set_slots(b->pad[GEX_BIND_LASH], GEX_PAD_SOUTH, GEX_PAD_LB, GEX_PAD_LT);
        set_slots(b->pad[GEX_BIND_RUN], GEX_PAD_WEST, GEX_PAD_RB, GEX_PAD_RT);
#else
        /* Default LibreGecko layout: A=Jump, X=Whip, B/LB/LT=Lash, Y/RB/RT=Run */
        set_slots(b->pad[GEX_BIND_JUMP], GEX_PAD_SOUTH);
        set_slots(b->pad[GEX_BIND_WHIP], GEX_PAD_WEST);
        set_slots(b->pad[GEX_BIND_LASH], GEX_PAD_EAST, GEX_PAD_LB, GEX_PAD_LT);
        set_slots(b->pad[GEX_BIND_RUN], GEX_PAD_NORTH, GEX_PAD_RB, GEX_PAD_RT);
#endif
        break;
    }

    /* Menu */
    set_slots(b->pad[GEX_BIND_MENU_UP], GEX_PAD_UP);
    set_slots(b->pad[GEX_BIND_MENU_DOWN], GEX_PAD_DOWN);
    set_slots(b->pad[GEX_BIND_MENU_LEFT], GEX_PAD_LEFT);
    set_slots(b->pad[GEX_BIND_MENU_RIGHT], GEX_PAD_RIGHT);
    set_slots(b->pad[GEX_BIND_MENU_CONFIRM], GEX_PAD_SOUTH, GEX_PAD_START);
    set_slots(b->pad[GEX_BIND_MENU_BACK], GEX_PAD_EAST, GEX_PAD_BACK);
}

void gex_input_bindings_set_defaults(GexInputBindings *b) {
    if (!b)
        return;
    gex_input_bindings_set_kb_defaults(b);
    gex_input_bindings_set_pad_preset(b, GEX_PAD_PRESET_DEFAULT);
    b->pad_deadzone = 30;
    b->pad_stick_as_dpad = 1;
    b->pad_trigger_threshold = 25;
}

void gex_input_bindings_set_controller_preset(GexInputBindings *b, int profile, int preset) {
    gex_input_bindings_set_pad_preset(b, preset);
    if (!b || profile != GEX_CONTROLLER_WII_NUNCHUK)
        return;
    set_slots(b->pad[GEX_BIND_UP], GEX_PAD_UP, GEX_PAD_STICK_UP);
    set_slots(b->pad[GEX_BIND_DOWN], GEX_PAD_DOWN, GEX_PAD_STICK_DOWN);
    set_slots(b->pad[GEX_BIND_LEFT], GEX_PAD_LEFT, GEX_PAD_STICK_LEFT);
    set_slots(b->pad[GEX_BIND_RIGHT], GEX_PAD_RIGHT, GEX_PAD_STICK_RIGHT);
    set_slots(b->pad[GEX_BIND_MENU_UP], GEX_PAD_UP, GEX_PAD_STICK_UP);
    set_slots(b->pad[GEX_BIND_MENU_DOWN], GEX_PAD_DOWN, GEX_PAD_STICK_DOWN);
    set_slots(b->pad[GEX_BIND_MENU_LEFT], GEX_PAD_LEFT, GEX_PAD_STICK_LEFT);
    set_slots(b->pad[GEX_BIND_MENU_RIGHT], GEX_PAD_RIGHT, GEX_PAD_STICK_RIGHT);
    if (preset != GEX_PAD_PRESET_DEFAULT)
        return;
    set_slots(b->pad[GEX_BIND_JUMP], GEX_PAD_SOUTH);
    set_slots(b->pad[GEX_BIND_RUN], GEX_PAD_RT);
    set_slots(b->pad[GEX_BIND_WHIP], GEX_PAD_LT);
    set_slots(b->pad[GEX_BIND_LASH], GEX_PAD_LB);
    set_slots(b->pad[GEX_BIND_MENU_CONFIRM], GEX_PAD_SOUTH);
    set_slots(b->pad[GEX_BIND_MENU_BACK], GEX_PAD_RT);
}

int gex_input_bindings_detect_controller_preset(const GexInputBindings *b, int profile) {
    if (!b)
        return -1;
    for (int preset = 0; preset < GEX_PAD_PRESET_COUNT; ++preset) {
        GexInputBindings ref{};
        gex_input_bindings_set_controller_preset(&ref, profile, preset);
        if (std::memcmp(b->pad, ref.pad, sizeof(ref.pad)) == 0)
            return preset;
    }
    return -1;
}

void gex_input_bindings_clamp(GexInputBindings *b) {
    if (!b)
        return;
    for (int a = 0; a < GEX_BIND_ACTION_COUNT; ++a) {
        for (int s = 0; s < GEX_BIND_MAX_SLOTS; ++s) {
            if (!is_valid_key_code(b->kb[a][s]))
                b->kb[a][s] = 0;
            if (!is_valid_pad_bit(b->pad[a][s]))
                b->pad[a][s] = 0;
        }
        compact_slots(b->kb[a]);
        compact_slots(b->pad[a]);
    }
    /* Never allow Menu Confirm to become completely empty on either device */
    if (b->kb[GEX_BIND_MENU_CONFIRM][0] == 0)
        b->kb[GEX_BIND_MENU_CONFIRM][0] = 0x0D;
    if (b->pad[GEX_BIND_MENU_CONFIRM][0] == 0)
        b->pad[GEX_BIND_MENU_CONFIRM][0] = GEX_PAD_SOUTH;

    b->pad_deadzone = clamp_int(b->pad_deadzone, 10, 80);
    b->pad_stick_as_dpad = b->pad_stick_as_dpad ? 1 : 0;
    b->pad_trigger_threshold = clamp_int(b->pad_trigger_threshold, 10, 90);
}

int gex_input_bindings_detect_pad_preset(const GexInputBindings *b) {
    if (!b)
        return -1;
    for (int p = 0; p < GEX_PAD_PRESET_COUNT; ++p) {
        GexInputBindings ref{};
        gex_input_bindings_set_pad_preset(&ref, p);
        if (std::memcmp(b->pad, ref.pad, sizeof(ref.pad)) == 0)
            return p;
    }
    return -1;
}

int gex_input_bindings_count(const GexInputBindings *b, int device, int action) {
    const uint32_t *slots = action_slots_const(b, device, action);
    if (!slots)
        return 0;
    int n = 0;
    for (int i = 0; i < GEX_BIND_MAX_SLOTS; ++i) {
        if (slots[i] != 0)
            ++n;
    }
    return n;
}

int gex_input_bindings_has(const GexInputBindings *b, int device, int action, uint32_t code) {
    if (code == 0)
        return 0;
    const uint32_t *slots = action_slots_const(b, device, action);
    if (!slots)
        return 0;
    for (int i = 0; i < GEX_BIND_MAX_SLOTS; ++i) {
        if (slots[i] == code)
            return 1;
    }
    return 0;
}

int gex_input_bindings_can_remove(const GexInputBindings *b, int device, int action, int slot) {
    const uint32_t *slots = action_slots_const(b, device, action);
    if (!slots || slot < 0 || slot >= GEX_BIND_MAX_SLOTS || slots[slot] == 0)
        return 0;
    if (action == GEX_BIND_MENU_CONFIRM && gex_input_bindings_count(b, device, action) <= 1)
        return 0;
    return 1;
}

int gex_input_bindings_remove(GexInputBindings *b, int device, int action, int slot) {
    if (!gex_input_bindings_can_remove(b, device, action, slot))
        return 0;
    uint32_t *slots = action_slots(b, device, action);
    slots[slot] = 0;
    compact_slots(slots);
    return 1;
}

int gex_input_bindings_find_overlap(const GexInputBindings *b, int device, int target_action, uint32_t code) {
    if (!b || code == 0 || target_action < 0 || target_action >= GEX_BIND_ACTION_COUNT)
        return -1;
    const int scope_start = is_menu_action(target_action) ? GEX_BIND_MENU_UP : 0;
    const int scope_end = is_menu_action(target_action) ? GEX_BIND_ACTION_COUNT : GEX_BIND_GAMEPLAY_COUNT;
    for (int a = scope_start; a < scope_end; ++a) {
        if (a == target_action)
            continue;
        if (gex_input_bindings_has(b, device, a, code))
            return a;
    }
    return -1;
}

int gex_input_bindings_apply(GexInputBindings *b, int device, int target_action, int slot, uint32_t code,
                             int overlap_mode) {
    uint32_t *target_slots = action_slots(b, device, target_action);
    if (!target_slots || slot < 0 || slot >= GEX_BIND_MAX_SLOTS)
        return 0;
    if (device == GEX_INPUT_DEVICE_CONTROLLER ? !is_valid_pad_bit(code) : !is_valid_key_code(code))
        return 0;

    const uint32_t old_code = target_slots[slot];

    if (overlap_mode == GEX_OVERLAP_REPLACE || overlap_mode == GEX_OVERLAP_SWAP) {
        const int scope_start = is_menu_action(target_action) ? GEX_BIND_MENU_UP : 0;
        const int scope_end = is_menu_action(target_action) ? GEX_BIND_ACTION_COUNT : GEX_BIND_GAMEPLAY_COUNT;
        for (int a = scope_start; a < scope_end; ++a) {
            if (a == target_action)
                continue;
            uint32_t *other_slots = action_slots(b, device, a);
            for (int s = 0; s < GEX_BIND_MAX_SLOTS; ++s) {
                if (other_slots[s] != code)
                    continue;
                if (overlap_mode == GEX_OVERLAP_SWAP && old_code != 0) {
                    other_slots[s] = old_code;
                    compact_slots(other_slots);
                } else {
                    /* Respect Menu Confirm last-binding guard */
                    if (a == GEX_BIND_MENU_CONFIRM && gex_input_bindings_count(b, device, a) <= 1) {
                        if (old_code != 0) {
                            other_slots[s] = old_code;
                            compact_slots(other_slots);
                        } else {
                            return 0;
                        }
                    } else {
                        other_slots[s] = 0;
                        compact_slots(other_slots);
                    }
                }
                break;
            }
        }
    }

    target_slots[slot] = code;
    compact_slots(target_slots);
    return 1;
}

const char *gex_input_action_name(int action) {
    switch (action) {
    case GEX_BIND_UP:
        return "Up";
    case GEX_BIND_DOWN:
        return "Down";
    case GEX_BIND_LEFT:
        return "Left";
    case GEX_BIND_RIGHT:
        return "Right";
    case GEX_BIND_JUMP:
        return "Jump";
    case GEX_BIND_WHIP:
        return "Whip";
    case GEX_BIND_LASH:
        return "Lash";
    case GEX_BIND_RUN:
        return "Run";
    case GEX_BIND_PAUSE:
        return "Pause";
    case GEX_BIND_MENU_UP:
        return "Menu Up";
    case GEX_BIND_MENU_DOWN:
        return "Menu Down";
    case GEX_BIND_MENU_LEFT:
        return "Menu Left";
    case GEX_BIND_MENU_RIGHT:
        return "Menu Right";
    case GEX_BIND_MENU_CONFIRM:
        return "Confirm";
    case GEX_BIND_MENU_BACK:
        return "Back";
    default:
        return "Unknown";
    }
}

const char *gex_input_pad_preset_name(int preset) {
    switch (preset) {
    case GEX_PAD_PRESET_DEFAULT:
        return "Default";
    case GEX_PAD_PRESET_CLASSIC_3DO:
        return "Classic";
    case GEX_PAD_PRESET_MODERN:
        return "Modern";
    default:
        return "Custom";
    }
}

const char *gex_input_key_name(uint32_t vk) {
    static char single_buf[4][8];
    static int buf_idx = 0;
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        char *dst = single_buf[buf_idx++ & 3];
        dst[0] = static_cast<char>(vk);
        dst[1] = '\0';
        return dst;
    }
    if (vk >= 0x70 && vk <= 0x7B) {
        char *dst = single_buf[buf_idx++ & 3];
        std::snprintf(dst, 8, "F%u", static_cast<unsigned>(vk - 0x70 + 1));
        return dst;
    }
    switch (vk) {
    case 0x08:
        return "Bksp";
    case 0x09:
        return "Tab";
    case 0x0D:
        return "Enter";
    case 0x10:
        return "Shift";
    case 0x11:
        return "Ctrl";
    case 0x12:
        return "Alt";
    case 0x1B:
        return "Esc";
    case 0x20:
        return "Space";
    case 0x21:
        return "PgUp";
    case 0x22:
        return "PgDn";
    case 0x23:
        return "End";
    case 0x24:
        return "Home";
    case 0x25:
        return "Left";
    case 0x26:
        return "Up";
    case 0x27:
        return "Right";
    case 0x28:
        return "Down";
    case 0x2D:
        return "Ins";
    case 0x2E:
        return "Del";
    default: {
        char *dst = single_buf[buf_idx++ & 3];
        std::snprintf(dst, 8, "K%02X", static_cast<unsigned>(vk & 0xFF));
        return dst;
    }
    }
}

const char *gex_input_pad_button_name(uint32_t bit) {
    switch (bit) {
    case GEX_PAD_UP:
        return "D-Up";
    case GEX_PAD_DOWN:
        return "D-Dn";
    case GEX_PAD_LEFT:
        return "D-Lt";
    case GEX_PAD_RIGHT:
        return "D-Rt";
    case GEX_PAD_SOUTH:
        return "A";
    case GEX_PAD_WEST:
        return "X";
    case GEX_PAD_EAST:
        return "B";
    case GEX_PAD_NORTH:
        return "Y";
    case GEX_PAD_START:
        return "Start";
    case GEX_PAD_BACK:
        return "Back";
    case GEX_PAD_LB:
        return "LB";
    case GEX_PAD_RB:
        return "RB";
    case GEX_PAD_LT:
        return "LT";
    case GEX_PAD_RT:
        return "RT";
    case GEX_PAD_L3:
        return "L3";
    case GEX_PAD_R3:
        return "R3";
    case GEX_PAD_STICK_UP:
        return "N-Up";
    case GEX_PAD_STICK_DOWN:
        return "N-Down";
    case GEX_PAD_STICK_LEFT:
        return "N-Left";
    case GEX_PAD_STICK_RIGHT:
        return "N-Right";
    default:
        return "Btn";
    }
}

const char *gex_input_code_name(int device, uint32_t code) {
    if (code == 0)
        return "None";
    return (device == GEX_INPUT_DEVICE_CONTROLLER) ? gex_input_pad_button_name(code) : gex_input_key_name(code);
}

void gex_input_capture_begin(int device) {
    g_capture_active = true;
    g_capture_device = (device == GEX_INPUT_DEVICE_CONTROLLER) ? GEX_INPUT_DEVICE_CONTROLLER : GEX_INPUT_DEVICE_KEYBOARD;
    g_capture_ready = false;
    g_capture_code = 0;
    g_capture_controller_profile = GEX_CONTROLLER_SHARED;
}

void gex_input_capture_controller(int profile) {
    gex_input_capture_begin(GEX_INPUT_DEVICE_CONTROLLER);
    g_capture_controller_profile = clamp_int(profile, GEX_CONTROLLER_SHARED, GEX_CONTROLLER_PROFILE_COUNT - 1);
}

int gex_input_capture_controller_profile(void) {
    return g_capture_controller_profile;
}

void gex_input_capture_cancel(void) {
    g_capture_active = false;
    g_capture_ready = false;
    g_capture_code = 0;
}

int gex_input_capture_active(void) {
    return g_capture_active ? 1 : 0;
}

int gex_input_capture_device(void) {
    return g_capture_device;
}

void gex_input_capture_submit(int device, uint32_t code) {
    if (!g_capture_active || device != g_capture_device || g_capture_ready || code == 0)
        return;
    g_capture_code = code;
    g_capture_ready = true;
}

int gex_input_capture_poll(uint32_t *out_code) {
    if (!g_capture_active || !g_capture_ready)
        return 0;
    if (out_code)
        *out_code = g_capture_code;
    g_capture_active = false;
    g_capture_ready = false;
    g_capture_code = 0;
    return 1;
}

void gex_input_set_last_device(int device) {
    g_last_device = (device == GEX_INPUT_DEVICE_CONTROLLER) ? GEX_INPUT_DEVICE_CONTROLLER : GEX_INPUT_DEVICE_KEYBOARD;
}

int gex_input_last_device(void) {
    return g_last_device;
}

void gex_input_set_controller_profile(int profile) {
    g_controller_profile = clamp_int(profile, GEX_CONTROLLER_SHARED, GEX_CONTROLLER_PROFILE_COUNT - 1);
}

int gex_input_controller_profile(void) {
    return g_controller_profile;
}

void gex_input_set_live_actions(int device, uint32_t action_mask) {
    const int idx = (device == GEX_INPUT_DEVICE_CONTROLLER) ? 1 : 0;
    g_live_actions[idx] = action_mask;
}

uint32_t gex_input_get_live_actions(int device) {
    const int idx = (device == GEX_INPUT_DEVICE_CONTROLLER) ? 1 : 0;
    return g_live_actions[idx];
}

void gex_input_set_live_stick(int x, int y) {
    g_live_stick_x = x;
    g_live_stick_y = y;
}

void gex_input_get_live_stick(int *out_x, int *out_y) {
    if (out_x)
        *out_x = g_live_stick_x;
    if (out_y)
        *out_y = g_live_stick_y;
}

void gex_input_signal_ui_clear(void) {
    g_ui_clear_pending = true;
}

int gex_input_consume_ui_clear(void) {
    if (!g_ui_clear_pending)
        return 0;
    g_ui_clear_pending = false;
    return 1;
}

void gex_input_signal_ui_tab(int delta) {
    if (delta < 0)
        g_ui_tab_delta = -1;
    else if (delta > 0)
        g_ui_tab_delta = 1;
}

int gex_input_consume_ui_tab(void) {
    const int d = g_ui_tab_delta;
    g_ui_tab_delta = 0;
    return d;
}

} // extern "C"
