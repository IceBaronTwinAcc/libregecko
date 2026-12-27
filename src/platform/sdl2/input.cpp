#include "input.h"
#include "../pcm_output.h"

#include <algorithm>

namespace {

unsigned virtual_key(SDL_Keycode symbol) {
    if (symbol >= SDLK_a && symbol <= SDLK_z)
        return static_cast<unsigned>(symbol - SDLK_a + 'A');
    if (symbol >= SDLK_0 && symbol <= SDLK_9)
        return static_cast<unsigned>(symbol);
    if (symbol >= SDLK_F1 && symbol <= SDLK_F12)
        return static_cast<unsigned>(symbol - SDLK_F1 + 0x70);
    switch (symbol) {
    case SDLK_BACKSPACE:
        return 0x08;
    case SDLK_TAB:
        return 0x09;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return 0x0d;
    case SDLK_LSHIFT:
    case SDLK_RSHIFT:
        return 0x10;
    case SDLK_LCTRL:
    case SDLK_RCTRL:
        return 0x11;
    case SDLK_LALT:
    case SDLK_RALT:
        return 0x12;
    case SDLK_PAUSE:
        return 0x13;
    case SDLK_ESCAPE:
        return 0x1b;
    case SDLK_SPACE:
        return 0x20;
    case SDLK_PAGEUP:
        return 0x21;
    case SDLK_PAGEDOWN:
        return 0x22;
    case SDLK_END:
        return 0x23;
    case SDLK_HOME:
        return 0x24;
    case SDLK_LEFT:
        return 0x25;
    case SDLK_UP:
        return 0x26;
    case SDLK_RIGHT:
        return 0x27;
    case SDLK_DOWN:
        return 0x28;
    case SDLK_INSERT:
        return 0x2d;
    case SDLK_DELETE:
        return 0x2e;
    default:
        return 0;
    }
}

} // namespace

bool gex::SdlInputBackend::init() {
    if (ogc) {
        SDL_setenv("SDL_WII_JOYSTICK_SPLIT", "0", 1);
        SDL_setenv("SDL_WII_JOYSTICK_SIDEWAYS", "0", 1);
        SDL_SetHintWithPriority(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0", SDL_HINT_OVERRIDE);
    }
    for (unsigned i = 0; i < (ogc ? gamepads.size() : 1); ++i)
        if (!gamepads[i].init())
            return false;
    return !ogc || gamecube_exit.init();
}

bool gex::SdlInputBackend::handle_controller_event(const SDL_Event &event) {
    bool handled = false;
    for (unsigned i = 0; i < (ogc ? gamepads.size() : 1); ++i)
        handled = gamepads[i].handle_event(event) || handled;
    if (ogc)
        handled = gamecube_exit.handle_event(event) || handled;
    return handled;
}

bool gex::SdlInputBackend::handle_app_event(const SDL_Event &event) {
    if (event.type == SDL_APP_WILLENTERBACKGROUND)
        keyboard_.focus(false);
    else if (event.type == SDL_APP_DIDENTERFOREGROUND)
        keyboard_.focus(true);
    else
        return false;
    return true;
}

bool gex::SdlInputBackend::handle_event(const SDL_Event &event) {
    if (handle_controller_event(event))
        return true;
    if (event.type == SDL_QUIT) {
        open = false;
    } else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
        const bool down = event.type == SDL_KEYDOWN;
        keyboard_.key(virtual_key(event.key.keysym.sym), down);
        if (down && event.key.keysym.sym == SDLK_BACKSPACE)
            keyboard_.character('\b');
    } else if (event.type == SDL_TEXTINPUT) {
        const auto ch = static_cast<unsigned char>(event.text.text[0]);
        if (ch && event.text.text[1] == '\0')
            keyboard_.character(ch);
    } else {
        return false;
    }
    return true;
}

bool gex::SdlInputBackend::pump() {
    pcm_poll_idle();
    SDL_Event event;
    while (SDL_PollEvent(&event))
        handle_event(event);
    if (ogc && (gamepads[0].exit_pressed() || gamecube_exit.exit_pressed()))
        open = false;
    return open;
}

gex::InputFrame gex::SdlInputBackend::poll(bool sample_primary) {
    auto frame = keyboard_.read_actions(sample_primary);
    merge(sample_primary, frame);
    return frame;
}

bool gex::SdlInputBackend::read_joystick(unsigned id, GexJoystickState *state) {
    if (!ogc || id >= gamepads.size() || !state)
        return false;
    const auto pad = gamepads[id].read();
    if (!pad)
        return false;
    state->x = static_cast<unsigned>(std::clamp(pad->x, -32768, 32767) + 32768);
    state->y = static_cast<unsigned>(std::clamp(pad->y, -32768, 32767) + 32768);
    state->buttons = ((pad->buttons & PadEast) ? 1u : 0u) | ((pad->buttons & PadSouth) ? 2u : 0u) |
                     ((pad->buttons & PadWest) ? 4u : 0u) | ((pad->buttons & PadNorth) || pad->rt > 16384 ? 8u : 0u);
    return true;
}

void gex::SdlInputBackend::set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) {
    if (id < gamepads.size())
        gamepads[id].set_rumble(intensity, duration_ms);
}
