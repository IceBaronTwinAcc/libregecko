#pragma once

#include "../gamepad.h"

#include <SDL.h>

namespace gex {

class SdlGamepad {
  public:
    explicit SdlGamepad(unsigned slot = 0, bool ogc = false, bool prefer_remote = true, bool wiiu = false)
        : slot(slot), ogc(ogc), prefer_remote(prefer_remote), wiiu(wiiu) {}
    ~SdlGamepad();
    SdlGamepad(const SdlGamepad &) = delete;
    SdlGamepad &operator=(const SdlGamepad &) = delete;
    bool init();
    bool handle_event(const SDL_Event &event);
    bool connected() const;
    std::optional<GamepadState> read() const;
    bool exit_pressed() const;
    void set_rumble(float intensity, std::uint32_t duration_ms);
    void merge(bool sample_primary, InputFrame &frame, bool active_only = false) {
        if (controller && !connected())
            refresh();
        actions.merge(read(), sample_primary, frame, active_only);
    }
    bool skip_pressed() const {
        const auto state = read();
        return state && state->skip_pressed();
    }

  private:
    void refresh();
    SDL_GameController *controller{};
    bool initialized{};
    GamepadActions actions;
    unsigned slot{};
    bool ogc{}, prefer_remote{true}, wiiu{};
    int profile{};
};

} // namespace gex
