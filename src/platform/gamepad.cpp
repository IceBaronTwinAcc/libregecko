#include "gamepad.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"

namespace gex {

void apply_pause_input(InputFrame &frame) {
    // Use the PC gameplay pause, not the legacy console black-screen pause action.
    const bool gameplay = gGameLevelFlowState == 1 && !gDemoShowing && !gLevelM1EnterLevelStateFlag &&
                          (gCurrentLevelIndex < 63 || gCurrentLevelIndex > 69);
    if (gGraphicsRedrawRequested && gMusicPlaybackPaused) {
        gGraphicsRedrawRequested = 0;
        gMusicPlaybackPaused = 0;
    } else if (gameplay && !gGraphicsRedrawRequested) {
        gGraphicsRedrawRequested = 1;
        gMusicPlaybackPaused = 1;
    } else if (!frame.character) {
        frame.character = 0x1b;
    }
}

void GamepadActions::merge(GamepadState pad, bool sample_primary, InputFrame &frame) {
    constexpr int deadzone = 10000;
    if (pad.y < -deadzone)
        pad.buttons |= PadUp;
    if (pad.y > deadzone)
        pad.buttons |= PadDown;
    if (pad.x < -deadzone)
        pad.buttons |= PadLeft;
    if (pad.x > deadzone)
        pad.buttons |= PadRight;
    const auto pressed = pad.buttons & ~previous;
    previous = pad.buttons;
    if (!frame.focused)
        return;

    constexpr struct {
        unsigned mask;
        Action mapped;
    } bindings[] = {{PadUp, Action::Up},       {PadDown, Action::Down},          {PadLeft, Action::Left},
                    {PadRight, Action::Right}, {PadSouth, Action::Jump},         {PadWest, Action::Whip},
                    {PadEast, Action::Lash},   {PadNorth | PadRun, Action::Run}, {PadAltLash, Action::AlternateLash}};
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
