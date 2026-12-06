#include "dc_platform.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"

#include <dc/maple.h>
#include <dc/maple/controller.h>
#include <dc/maple/purupuru.h>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kAnalogDeadzone = 40;

const cont_state_t *read_controller_state(unsigned id) {
    maple_device_t *dev = maple_enum_type(static_cast<int>(id), MAPLE_FUNC_CONTROLLER);
    if (!dev)
        return nullptr;
    return static_cast<const cont_state_t *>(maple_dev_status(dev));
}

} // namespace

namespace gex::dc {

InputFrame DreamcastInputBackend::poll(bool sample_primary) {
    update_vmu_lcd();

    InputFrame frame{};
    frame.focused = true;

    const auto *state = read_controller_state(0);
    const std::uint32_t btn = state ? state->buttons : 0u;
    const std::uint32_t pressed = btn & ~prev_buttons_;
    prev_buttons_ = btn;

    const bool up = (btn & CONT_DPAD_UP) != 0 || (state && state->joyy < -kAnalogDeadzone);
    const bool down = (btn & CONT_DPAD_DOWN) != 0 || (state && state->joyy > kAnalogDeadzone);
    const bool left = (btn & CONT_DPAD_LEFT) != 0 || (state && state->joyx < -kAnalogDeadzone);
    const bool right = (btn & CONT_DPAD_RIGHT) != 0 || (state && state->joyx > kAnalogDeadzone);

    std::uint32_t bits = 0;
    if (up)
        bits |= action(Action::Up);
    if (down)
        bits |= action(Action::Down);
    if (left)
        bits |= action(Action::Left);
    if (right)
        bits |= action(Action::Right);
    if (btn & CONT_A)
        bits |= action(Action::Jump);
    if (btn & CONT_X)
        bits |= action(Action::Whip);
    if (btn & CONT_B)
        bits |= action(Action::Lash);
    if ((btn & CONT_Y) || (state && state->rtrig > 64))
        bits |= action(Action::Run);
    if (state && state->ltrig > 64)
        bits |= action(Action::AlternateLash);

    if (sample_primary)
        frame.primary = bits;
    frame.secondary = 0;

    if (pressed & CONT_DPAD_UP)
        frame.direction = MenuDirection::Up;
    else if (pressed & CONT_DPAD_DOWN)
        frame.direction = MenuDirection::Down;
    else if (pressed & CONT_DPAD_LEFT)
        frame.direction = MenuDirection::Left;
    else if (pressed & CONT_DPAD_RIGHT)
        frame.direction = MenuDirection::Right;

    if (pressed & CONT_START) {
        // In active gameplay levels (gGameLevelFlowState == 1, excluding demos, the overworld map,
        // and menu/UI levels 63..69), Start toggles the vanilla PC pause loop
        // (gGraphicsRedrawRequested + gMusicPlaybackPaused) rather than the leftover 3DO/PS1
        // Action::LegacyConsolePause black-screen handler. Everywhere else, Start sends ESC (0x1b).
        const bool in_gameplay_level = gGameLevelFlowState == 1 && !gDemoShowing && !gLevelM1EnterLevelStateFlag &&
                                       (gCurrentLevelIndex < 63 || gCurrentLevelIndex > 69);
        if (gGraphicsRedrawRequested != 0 && gMusicPlaybackPaused != 0) {
            gGraphicsRedrawRequested = 0;
            gMusicPlaybackPaused = 0;
        } else if (in_gameplay_level && gGraphicsRedrawRequested == 0) {
            gGraphicsRedrawRequested = 1;
            gMusicPlaybackPaused = 1;
        } else {
            frame.character = 0x1b;
        }
    } else if (pressed & CONT_A) {
        frame.character = '\r';
    }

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
