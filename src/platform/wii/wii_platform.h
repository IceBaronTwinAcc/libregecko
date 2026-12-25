#pragma once

#include "../gamepad.h"
#include "gex/platform/video.h"

namespace gex::wii {

std::optional<GamepadState> read_gamepad(unsigned id);
bool scan_controllers();

class WiiInputBackend final : public InputBackend {
  public:
    InputFrame poll(bool sample_primary) override;
    bool read_joystick(unsigned id, GexJoystickState *state) override;

  private:
    GamepadActions actions;
    bool connected{};
    int profile{};
};

} // namespace gex::wii
