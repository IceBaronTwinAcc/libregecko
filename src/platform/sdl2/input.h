#pragma once

#include "gamepad.h"
#include "gex/platform/video.h"

#include <array>

namespace gex {

class SdlInputBackend final : public InputBackend {
  public:
    explicit SdlInputBackend(Keyboard &keyboard, bool ogc = false)
        : keyboard_(keyboard), ogc(ogc),
          gamepads{{SdlGamepad(0, ogc), SdlGamepad(1, ogc), SdlGamepad(2, ogc), SdlGamepad(3, ogc)}},
          gamecube_exit(0, ogc, false) {}

    bool init();
    bool handle_controller_event(const SDL_Event &event);
    bool handle_app_event(const SDL_Event &event);
    bool handle_event(const SDL_Event &event);
    bool pump();
    bool skip_pressed() const {
        return keyboard_.focused() && gamepads[0].skip_pressed();
    }
    InputFrame poll(bool sample_primary) override;
    void merge(bool sample_primary, InputFrame &frame) {
        gamepads[0].merge(sample_primary, frame);
    }
    bool read_joystick(unsigned id, GexJoystickState *state) override;
    void set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) override;

  private:
    Keyboard &keyboard_;
    bool ogc{}, open{true};
    std::array<SdlGamepad, 4> gamepads;
    SdlGamepad gamecube_exit;
};

} // namespace gex
