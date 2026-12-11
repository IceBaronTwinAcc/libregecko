#include "gex/platform/video.h"
#include "gamepad.h"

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
    frame.character = take_character();
    if (frame.character == 0x1b)
        frame.character = 0;
    if (async_state(0x1b) & 1) {
        frame.character = 0;
        apply_pause_input(frame);
    }
    if (!frame.character) {
        if (async_state(0x25) & 1)
            frame.direction = MenuDirection::Left;
        else if (async_state(0x27) & 1)
            frame.direction = MenuDirection::Right;
        else if (async_state(0x26) & 1)
            frame.direction = MenuDirection::Up;
        else if (async_state(0x28) & 1)
            frame.direction = MenuDirection::Down;
    }
    if (sample_primary) {
        for (unsigned i = 0; i < 8; ++i)
            if (async_state(uint8_t(gKeyBindings[i].key)) < 0)
                frame.primary |= action(static_cast<Action>(i));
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
            frame.secondary |= action(Action::Lash) | action(Action::AlternateLash);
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
