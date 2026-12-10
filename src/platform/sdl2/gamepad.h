#pragma once

#include "../gamepad.h"

#include <SDL.h>

namespace gex {

class SdlGamepad {
  public:
    SdlGamepad() = default;
    ~SdlGamepad();
    SdlGamepad(const SdlGamepad &) = delete;
    SdlGamepad &operator=(const SdlGamepad &) = delete;
    void init();
    bool handle_event(const SDL_Event &event);
    bool connected() const;
    void merge(bool sample_primary, InputFrame &frame) {
        if (controller && !connected())
            refresh();
        actions.merge(read(), sample_primary, frame);
    }
    bool skip_pressed() const {
        const auto state = read();
        return state && state->skip_pressed();
    }

  private:
    void refresh();
    std::optional<GamepadState> read() const;

    SDL_GameController *controller{};
    bool initialized{};
    GamepadActions actions;
};

} // namespace gex
