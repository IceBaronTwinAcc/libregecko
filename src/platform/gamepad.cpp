#include "gamepad.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_bindings.h"
#include "gex/game/pause_menu.h"
#include "gex/game/settings.h"

namespace gex {

namespace {

bool pause_gameplay() {
    if (gGameLevelFlowState != 1 || gDemoShowing || gLevelM1ExitLevelStateFlag ||
        (gCurrentLevelIndex >= 63 && gCurrentLevelIndex <= 69) || gGraphicsRedrawRequested || gex_pause_menu_active())
        return false;
    gex_music_set_pause_fade(256, 1);
    gGraphicsRedrawRequested = 1;
    gMusicPlaybackPaused = 1;
    return true;
}

unsigned pad_action_mask(const GexInputBindings &b, int action_id) {
    unsigned mask = 0;
    for (int s = 0; s < GEX_BIND_MAX_SLOTS; ++s)
        mask |= b.pad[action_id][s];
    return mask;
}

} // namespace

void apply_pause_input(InputFrame &frame) {
    if (gex_pause_menu_active()) {
        frame.character = 0x1b;
    } else if (gGraphicsRedrawRequested && gMusicPlaybackPaused) {
        gGraphicsRedrawRequested = 0;
        gMusicPlaybackPaused = 0;
        gex_music_set_pause_fade(256, 0);
    } else if (!pause_gameplay() && !frame.character) {
        frame.character = 0x1b;
    }
}

void GamepadActions::disconnect() {
    previous = 0;
    disconnect_pending = true;
    awaiting_replacement = true;
    gex_input_set_live_stick(0, 0);
    gex_input_set_live_actions(GEX_INPUT_DEVICE_CONTROLLER, 0);
}

void GamepadActions::merge(std::optional<GamepadState> state, bool sample_primary, InputFrame &frame,
                           bool active_only) {
    if (disconnect_pending) {
#ifdef __DREAMCAST__
        constexpr bool pause_on_disconnect = true;
#else
        const bool pause_on_disconnect = gex_settings_get()->pause_on_controller_disconnect != 0;
#endif
        if (pause_on_disconnect)
            pause_gameplay();
        disconnect_pending = false;
    }
    if (!state) {
        if (!active_only) {
            gex_input_set_live_stick(0, 0);
            gex_input_set_live_actions(GEX_INPUT_DEVICE_CONTROLLER, 0);
        }
        return;
    }
    auto pad = *state;
    const auto &bindings = *gex_settings_controller_bindings(pad.profile);

    const int trig_thresh = (bindings.pad_trigger_threshold * 32767) / 100;
    if (pad.lt > trig_thresh)
        pad.buttons |= PadLT;
    if (pad.rt > trig_thresh)
        pad.buttons |= PadRT;

    if (bindings.pad_stick_as_dpad) {
        const int deadzone = (bindings.pad_deadzone * 32767) / 100;
        const bool separate_stick = pad.profile == GEX_CONTROLLER_WII_NUNCHUK;
        if (pad.y < -deadzone)
            pad.buttons |= separate_stick ? PadStickUp : PadUp;
        if (pad.y > deadzone)
            pad.buttons |= separate_stick ? PadStickDown : PadDown;
        if (pad.x < -deadzone)
            pad.buttons |= separate_stick ? PadStickLeft : PadLeft;
        if (pad.x > deadzone)
            pad.buttons |= separate_stick ? PadStickRight : PadRight;
    }

    // Buttons already held when a replacement connects are not new presses.
    const auto pressed = awaiting_replacement ? 0u : (pad.buttons & ~previous);
    awaiting_replacement = false;
    previous = pad.buttons;
    const int deadzone = (bindings.pad_deadzone * 32767) / 100;
    if (active_only && !pad.buttons && pad.x >= -deadzone && pad.x <= deadzone && pad.y >= -deadzone &&
        pad.y <= deadzone)
        return;
    gex_input_set_controller_profile(pad.profile);
    gex_input_set_live_stick(pad.x, pad.y);
    if (!frame.focused)
        return;

    if (gex_input_capture_active()) {
        const int profile = gex_input_capture_controller_profile();
        if (gex_input_capture_device() == GEX_INPUT_DEVICE_CONTROLLER && pressed != 0 &&
            (profile == pad.profile || (!active_only && profile == GEX_CONTROLLER_SHARED))) {
            for (unsigned bit = 0; bit < 20; ++bit) {
                const unsigned mask = 1u << bit;
                if (pressed & mask) {
                    gex_input_capture_submit(GEX_INPUT_DEVICE_CONTROLLER, mask);
                    break;
                }
            }
        }
        return;
    }

    if (pressed != 0)
        gex_input_set_last_device(GEX_INPUT_DEVICE_CONTROLLER);

    if (pressed & PadLB)
        gex_input_signal_ui_tab(-1);
    else if (pressed & PadRB)
        gex_input_signal_ui_tab(1);
    if (pressed & (pad.profile == GEX_CONTROLLER_WII_NUNCHUK ? PadLT : PadWest))
        gex_input_signal_ui_clear();

    static constexpr struct {
        int bind_action;
        Action mapped;
    } kGameplayMap[] = {
        {GEX_BIND_UP, Action::Up},       {GEX_BIND_DOWN, Action::Down}, {GEX_BIND_LEFT, Action::Left},
        {GEX_BIND_RIGHT, Action::Right}, {GEX_BIND_JUMP, Action::Jump}, {GEX_BIND_WHIP, Action::Whip},
        {GEX_BIND_LASH, Action::Lash},   {GEX_BIND_RUN, Action::Run},
    };

    uint32_t live_mask = 0;
    for (int a = 0; a < GEX_BIND_ACTION_COUNT; ++a) {
        if (pad.buttons & pad_action_mask(bindings, a))
            live_mask |= (1u << a);
    }
    gex_input_set_live_actions(GEX_INPUT_DEVICE_CONTROLLER, live_mask);

    if (sample_primary) {
        for (const auto &entry : kGameplayMap) {
            if (pad.buttons & pad_action_mask(bindings, entry.bind_action))
                frame.primary |= action(entry.mapped);
        }
    }

    if (frame.direction == MenuDirection::None && !frame.character) {
        if (pressed & pad_action_mask(bindings, GEX_BIND_MENU_UP))
            frame.direction = MenuDirection::Up;
        else if (pressed & pad_action_mask(bindings, GEX_BIND_MENU_DOWN))
            frame.direction = MenuDirection::Down;
        else if (pressed & pad_action_mask(bindings, GEX_BIND_MENU_LEFT))
            frame.direction = MenuDirection::Left;
        else if (pressed & pad_action_mask(bindings, GEX_BIND_MENU_RIGHT))
            frame.direction = MenuDirection::Right;
    }

    const unsigned pause_mask = pad_action_mask(bindings, GEX_BIND_PAUSE);
    const unsigned confirm_mask = pad_action_mask(bindings, GEX_BIND_MENU_CONFIRM);
    const unsigned back_mask = pad_action_mask(bindings, GEX_BIND_MENU_BACK);

    const bool in_gameplay = gGameLevelFlowState == 1 && !gDemoShowing && !gex_pause_menu_active() &&
                             !(gCurrentLevelIndex >= 63 && gCurrentLevelIndex <= 69);
    if (in_gameplay && (pressed & pause_mask)) {
        apply_pause_input(frame);
    } else if (gGraphicsRedrawRequested && gMusicPlaybackPaused && (pressed & pause_mask)) {
        apply_pause_input(frame);
    } else if (!frame.character) {
        if (pressed & back_mask)
            frame.character = 0x1b;
        else if (pressed & confirm_mask)
            frame.character = '\r';
        else if (pressed & pause_mask)
            apply_pause_input(frame);
    }
}

} // namespace gex
