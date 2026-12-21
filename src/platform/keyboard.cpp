#include "gex/platform/video.h"
#include "gamepad.h"
#include "gex/game/globals.h"
#include "gex/game/input_bindings.h"
#include "gex/game/pause_menu.h"
#include "gex/game/settings.h"

struct GexKeyBinding {
    char saved[16], name[16];
    int32_t defKey, key, id;
    char regName[16];
};
static_assert(sizeof(GexKeyBinding) == 60, "retail input binding layout");

extern "C" {
GexKeyBinding gKeyBindings[12]{
    {"Up", "Up", 0x26, 0x09480026, 0x40d, "Key_Up"},       {"Down", "Down", 0x28, 0x09500028, 0x410, "Key_Down"},
    {"Left", "Left", 0x25, 0x094b0025, 0x40e, "Key_Left"}, {"Right", "Right", 0x27, 0x094d0027, 0x40f, "Key_Right"},
    {"X", "X", 'X', 0x082d0058, 0x409, "Key_Jump"},        {"Z", "Z", 'Z', 0x082c005a, 0x40a, "Key_Whip"},
    {"C", "C", 'C', 0x082e0043, 0x40b, "Key_Lash"},        {"V", "V", 'V', 0x082f0056, 0x40c, "Key_Run"},
    {"Button 1", "Button 1", 2, 2, 0x40a, "Joy_Jump"},     {"Button 2", "Button 2", 4, 4, 0x40b, "Joy_Whip"},
    {"Button 3", "Button 3", 1, 1, 0x40c, "Joy_Lash"},     {"Button 4", "Button 4", 8, 8, 0x40d, "Joy_Run"},
};
uint32_t gInputJoystickEnabled = UINT32_MAX;
uint32_t JOYSTICK_xRange1, JOYSTICK_yRange1;
uint32_t JOYSTICK_xRange2, JOYSTICK_yRange2;
}

gex::InputFrame gex::Keyboard::read_actions(bool sample_primary) {
    InputFrame frame{};
    frame.focused = focused();
    if (!frame.focused)
        return frame;

    if (gex_input_capture_active()) {
        (void)take_character();
        if (gex_input_capture_device() == GEX_INPUT_DEVICE_KEYBOARD) {
            for (unsigned code = 1; code < keys.size(); ++code) {
                if (async_state(code) & 1) {
                    gex_input_capture_submit(GEX_INPUT_DEVICE_KEYBOARD, static_cast<uint16_t>(code));
                    break;
                }
            }
        }
        return frame;
    }

    const auto &bindings = gex_settings_get()->bindings;

    // Snapshot & consume edge-triggered presses once per frame across all keys.
    bool edge[256]{};
    bool held[256]{};
    bool any_edge = false;
    for (unsigned code = 1; code < keys.size(); ++code) {
        const short st = async_state(code);
        edge[code] = (st & 1) != 0;
        held[code] = st < 0;
        if (edge[code])
            any_edge = true;
    }
    if (any_edge)
        gex_input_set_last_device(GEX_INPUT_DEVICE_KEYBOARD);

    if (edge[0x2E] || edge[0x08])
        gex_input_signal_ui_clear();

    const auto action_pressed = [&](int a) -> bool {
        for (int s = 0; s < GEX_BIND_MAX_SLOTS; ++s) {
            const uint16_t k = bindings.kb[a][s];
            if (k > 0 && k < 256 && edge[k])
                return true;
        }
        return false;
    };
    const auto action_held = [&](int a) -> bool {
        for (int s = 0; s < GEX_BIND_MAX_SLOTS; ++s) {
            const uint16_t k = bindings.kb[a][s];
            if (k > 0 && k < 256 && held[k])
                return true;
        }
        return false;
    };

    uint32_t live_mask = 0;
    for (int a = 0; a < GEX_BIND_ACTION_COUNT; ++a) {
        if (action_held(a))
            live_mask |= (1u << a);
    }
    gex_input_set_live_actions(GEX_INPUT_DEVICE_KEYBOARD, live_mask);

    frame.character = take_character();
    if (frame.character == 0x1b)
        frame.character = 0;

    const bool pause_hit = action_pressed(GEX_BIND_PAUSE);
    const bool back_hit = action_pressed(GEX_BIND_MENU_BACK);
    const bool confirm_hit = action_pressed(GEX_BIND_MENU_CONFIRM);

    if (pause_hit) {
        frame.character = 0;
        apply_pause_input(frame);
    } else if (back_hit) {
        frame.character = 0x1b;
    } else if (confirm_hit && (!frame.character || frame.character == ' ')) {
        frame.character = '\r';
    }

    if (!frame.character) {
        if (action_pressed(GEX_BIND_MENU_LEFT))
            frame.direction = MenuDirection::Left;
        else if (action_pressed(GEX_BIND_MENU_RIGHT))
            frame.direction = MenuDirection::Right;
        else if (action_pressed(GEX_BIND_MENU_UP))
            frame.direction = MenuDirection::Up;
        else if (action_pressed(GEX_BIND_MENU_DOWN))
            frame.direction = MenuDirection::Down;
    }

    if (sample_primary) {
        static constexpr struct {
            int bind_action;
            Action mapped;
        } kGameplayMap[] = {
            {GEX_BIND_UP, Action::Up},       {GEX_BIND_DOWN, Action::Down}, {GEX_BIND_LEFT, Action::Left},
            {GEX_BIND_RIGHT, Action::Right}, {GEX_BIND_JUMP, Action::Jump}, {GEX_BIND_WHIP, Action::Whip},
            {GEX_BIND_LASH, Action::Lash},   {GEX_BIND_RUN, Action::Run},
        };
        for (const auto &entry : kGameplayMap) {
            if (action_held(entry.bind_action))
                frame.primary |= action(entry.mapped);
        }
    }
    return frame;
}

gex::InputFrame gex::VideoWindow::read_actions(bool sample_primary) {
    auto frame = keyboard().read_actions(sample_primary);
    if (!frame.focused)
        return frame;
    GexJoystickState stick;
    if (gInputJoystickEnabled != UINT32_MAX && gex_read_joystick(gInputJoystickEnabled, &stick)) {
        if (stick.buttons & gKeyBindings[8].key)
            frame.secondary |= action(Action::Jump);
        if (stick.buttons & gKeyBindings[9].key)
            frame.secondary |= action(Action::Whip);
        if (stick.buttons & gKeyBindings[10].key)
            frame.secondary |= action(Action::Lash);
        if (stick.buttons & gKeyBindings[11].key)
            frame.secondary |= action(Action::Run);
        if (stick.y < JOYSTICK_yRange1 - JOYSTICK_yRange2)
            frame.secondary |= action(Action::Up);
        if (stick.y > JOYSTICK_yRange1 + JOYSTICK_yRange2)
            frame.secondary |= action(Action::Down);
        if (stick.x < JOYSTICK_xRange1 - JOYSTICK_xRange2)
            frame.secondary |= action(Action::Left);
        if (stick.x > JOYSTICK_xRange1 + JOYSTICK_xRange2)
            frame.secondary |= action(Action::Right);
    }
    return frame;
}

void gex::Keyboard::focus(bool focused) {
    has_focus = focused;
    if (!focused) {
        keys.fill(0);
        pending_character = 0;
    }
}

void gex::Keyboard::key(unsigned code, bool down) {
    if (!code || code >= keys.size())
        return;
    auto &state = keys[code];
    if (down) {
        if (!(state & 2))
            state = 3;
    } else {
        state &= 1;
    }
}

unsigned char gex::Keyboard::take_character() {
    const auto value = pending_character;
    pending_character = 0;
    return value;
}

short gex::Keyboard::async_state(unsigned code) {
    if (code >= keys.size())
        return 0;
    auto &state = keys[code];
    const short result = static_cast<short>((state & 2 ? -32768 : 0) + (state & 1));
    state &= 2;
    return result;
}
