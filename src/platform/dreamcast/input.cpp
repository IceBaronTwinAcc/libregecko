#include "dc_platform.h"

#include <dc/maple.h>
#include <dc/maple/controller.h>
#include <dc/maple/keyboard.h>
#include <dc/maple/purupuru.h>

#include <algorithm>
#include <cmath>

namespace {

const cont_state_t *read_controller_state(unsigned id) {
    maple_device_t *dev = maple_enum_type(static_cast<int>(id), MAPLE_FUNC_CONTROLLER);
    if (!dev)
        return nullptr;
    return static_cast<const cont_state_t *>(maple_dev_status(dev));
}

unsigned arrow_key(kbd_key_t key) {
    switch (key) {
    case KBD_KEY_LEFT:
        return 0x25;
    case KBD_KEY_UP:
        return 0x26;
    case KBD_KEY_RIGHT:
        return 0x27;
    case KBD_KEY_DOWN:
        return 0x28;
    default:
        return 0;
    }
}

template <typename Handler> void drain_keyboard_queue(maple_device_t *device, Handler handle) {
    for (unsigned i = 0; i < KBD_QUEUE_SIZE; ++i) {
        const int event = kbd_queue_pop(device, false);
        if (event == KBD_QUEUE_END)
            break;
        kbd_mods_t mods{};
        kbd_leds_t leds{};
        mods.raw = static_cast<std::uint8_t>(event >> 8);
        leds.raw = static_cast<std::uint8_t>(event >> 16);
        handle(static_cast<kbd_key_t>(event & 0xff), mods, leds);
    }
}

void poll_keyboard(gex::Keyboard &keyboard) {
    auto *device = maple_enum_type(0, MAPLE_FUNC_KEYBOARD);
    const auto *state = kbd_get_state(device);
    if (!state) {
        keyboard.focus(false);
        return;
    }
    keyboard.focus(true);
    drain_keyboard_queue(device, [&](kbd_key_t key, kbd_mods_t mods, kbd_leds_t leds) {
        if (const unsigned arrow = arrow_key(key)) {
            keyboard.key(arrow, true);
            return;
        }
        unsigned char ch;
        switch (key) {
        case KBD_KEY_ENTER:
        case KBD_KEY_PAD_ENTER:
            ch = '\r';
            break;
        case KBD_KEY_ESCAPE:
            keyboard.key(0x1b, true);
            return;
        case KBD_KEY_BACKSPACE:
            ch = '\b';
            break;
        default:
            ch = kbd_key_to_ascii(key, state->region, mods, leds);
            break;
        }
        if (ch)
            keyboard.character(ch);
    });
    keyboard.key(0x1b, state->key_states[KBD_KEY_ESCAPE].is_down);
    keyboard.key(0x0d, state->key_states[KBD_KEY_ENTER].is_down || state->key_states[KBD_KEY_PAD_ENTER].is_down);
    keyboard.key(0x20, state->key_states[KBD_KEY_SPACE].is_down);
    keyboard.key(0x08, state->key_states[KBD_KEY_BACKSPACE].is_down);
    keyboard.key(0x09, state->key_states[KBD_KEY_TAB].is_down);
    keyboard.key(0x2e, state->key_states[KBD_KEY_DEL].is_down);
    for (unsigned key = KBD_KEY_RIGHT; key <= KBD_KEY_UP; ++key)
        keyboard.key(arrow_key(static_cast<kbd_key_t>(key)), state->key_states[key].is_down);
    for (unsigned key = KBD_KEY_A; key <= KBD_KEY_Z; ++key) {
        const auto letter = kbd_key_to_ascii(static_cast<kbd_key_t>(key), state->region, {}, {});
        if (letter >= 'a' && letter <= 'z')
            keyboard.key('A' + letter - 'a', state->key_states[key].is_down);
    }
}

} // namespace

namespace gex::dc {

unsigned startup_controller_buttons() {
    const auto *state = read_controller_state(0);
    return state ? state->buttons : 0;
}

unsigned poll_keyboard_movie_keys() {
    auto *device = maple_enum_type(0, MAPLE_FUNC_KEYBOARD);
    const auto *state = kbd_get_state(device);
    if (!state)
        return 0;
    // Don't replay text typed during a movie in the next menu.
    drain_keyboard_queue(device, [](auto, auto, auto) {});
    constexpr kbd_key_t skip_keys[]{KBD_KEY_ESCAPE, KBD_KEY_ENTER, KBD_KEY_PAD_ENTER, KBD_KEY_SPACE};
    unsigned held = 0;
    for (unsigned i = 0; i < sizeof(skip_keys) / sizeof(*skip_keys); ++i)
        if (state->key_states[skip_keys[i]].is_down)
            held |= 1u << i;
    return held;
}

InputFrame DreamcastInputBackend::poll(bool sample_primary) {
    update_vmu_lcd();

    poll_keyboard(keyboard_);
    auto frame = keyboard_.read_actions(sample_primary);
    frame.focused = true; // A disconnected keyboard does not affect controller input.
    auto *device = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    const unsigned address = device ? maple_addr(device->port, device->unit) : 0;
    if (controller_address_ && address != controller_address_)
        gamepad_.disconnect();
    controller_address_ = address;
    std::optional<GamepadState> pad;
    if (const auto *state = device ? static_cast<const cont_state_t *>(maple_dev_status(device)) : nullptr) {
        pad.emplace();
        constexpr struct {
            unsigned native;
            PadButton mapped;
        } bindings[] = {{CONT_DPAD_UP, PadUp},       {CONT_DPAD_DOWN, PadDown}, {CONT_DPAD_LEFT, PadLeft},
                        {CONT_DPAD_RIGHT, PadRight}, {CONT_A, PadSouth},        {CONT_X, PadWest},
                        {CONT_B, PadEast},           {CONT_Y, PadNorth},        {CONT_START, PadStart}};
        for (const auto &binding : bindings)
            if (state->buttons & binding.native)
                pad->buttons |= binding.mapped;
        pad->x = state->joyx * 256;
        pad->y = state->joyy * 256;
        pad->lt = static_cast<int>(state->ltrig) * 128;
        pad->rt = static_cast<int>(state->rtrig) * 128;
    }
    gamepad_.merge(pad, sample_primary, frame);
    return frame;
}

bool DreamcastInputBackend::read_joystick(unsigned id, GexJoystickState *out) {
    if (!out)
        return false;
    const auto *state = read_controller_state(id);
    if (!state)
        return false;

    const auto to_axis = [](int v) -> std::uint32_t {
        const int clamped = std::max(-128, std::min(127, v));
        return static_cast<std::uint32_t>((clamped + 128) * 257);
    };
    int x = state->joyx;
    int y = state->joyy;
    if (state->buttons & CONT_DPAD_LEFT)
        x = -128;
    else if (state->buttons & CONT_DPAD_RIGHT)
        x = 127;
    if (state->buttons & CONT_DPAD_UP)
        y = -128;
    else if (state->buttons & CONT_DPAD_DOWN)
        y = 127;

    out->x = to_axis(x);
    out->y = to_axis(y);
    // Match retail gKeyBindings[8..11]: bit 0 = Lash (1), bit 1 = Jump (2), bit 2 = Whip (4), bit 3 = Run (8).
    std::uint32_t buttons = 0;
    if (state->buttons & CONT_B)
        buttons |= 1u << 0;
    if (state->buttons & CONT_A)
        buttons |= 1u << 1;
    if (state->buttons & CONT_X)
        buttons |= 1u << 2;
    if ((state->buttons & CONT_Y) || state->rtrig > 64)
        buttons |= 1u << 3;
    out->buttons = buttons;
    return true;
}

void DreamcastInputBackend::set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) {
    maple_device_t *puru = maple_enum_type(static_cast<int>(id), MAPLE_FUNC_PURUPURU);
    if (!puru)
        return;
    purupuru_effect_t effect{};
    effect.motor = 1;
    if (intensity <= 0.0f || duration_ms == 0) {
        effect.fpow = 0;
        effect.bpow = 0;
        effect.freq = 0;
        effect.inc = 0;
    } else {
        const float clamped = std::max(0.0f, std::min(1.0f, intensity));
        const unsigned power = std::max(1u, static_cast<unsigned>(clamped * 7.0f + 0.5f));
        effect.fpow = power;
        effect.bpow = 0;
        effect.freq = 20;
        effect.inc = static_cast<std::uint8_t>(std::min<std::uint32_t>(255u, std::max<std::uint32_t>(1u, duration_ms / 16u)));
    }
    purupuru_rumble(puru, &effect);
}

} // namespace gex::dc

extern "C" bool gex_platform_read_joystick(unsigned id, GexJoystickState *state) {
    if (auto *backend = gex::active_input_backend())
        return backend->read_joystick(id, state);
    return false;
}
