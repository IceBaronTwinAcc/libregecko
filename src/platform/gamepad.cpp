#include "gamepad.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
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
}

void GamepadActions::merge(std::optional<GamepadState> state, bool sample_primary, InputFrame &frame) {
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
    if (!state)
        return;
    auto pad = *state;
    constexpr int deadzone = 10000;
    if (pad.y < -deadzone)
        pad.buttons |= PadUp;
    if (pad.y > deadzone)
        pad.buttons |= PadDown;
    if (pad.x < -deadzone)
        pad.buttons |= PadLeft;
    if (pad.x > deadzone)
        pad.buttons |= PadRight;
    // Buttons already held when a replacement connects are not new presses.
    const auto pressed = awaiting_replacement ? 0u : (pad.buttons & ~previous);
    awaiting_replacement = false;
    previous = pad.buttons;
    if (!frame.focused)
        return;

    constexpr struct {
        unsigned mask;
        Action mapped;
    } bindings[] = {{PadUp, Action::Up},       {PadDown, Action::Down}, {PadLeft, Action::Left},
                    {PadRight, Action::Right}, {PadSouth, Action::Jump}, {PadWest, Action::Whip},
                    {PadEast, Action::Lash},   {PadNorth, Action::Run}};
    if (sample_primary)
        for (const auto &binding : bindings)
            if (pad.buttons & binding.mask)
                frame.primary |= action(binding.mapped);

    if (frame.direction == MenuDirection::None && !frame.character) {
        if (pressed & PadUp)
            frame.direction = MenuDirection::Up;
        else if (pressed & PadDown)
            frame.direction = MenuDirection::Down;
        else if (pressed & PadLeft)
            frame.direction = MenuDirection::Left;
        else if (pressed & PadRight)
            frame.direction = MenuDirection::Right;
    }
    if (pressed & PadStart)
        apply_pause_input(frame);
    else if (!frame.character && (pressed & (PadBack | PadSouth)))
        frame.character = (pressed & PadBack) ? 0x1b : '\r';
}

} // namespace gex
