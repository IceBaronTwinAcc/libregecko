#pragma once

#include "gex/platform/input.h"

#include <optional>

namespace gex {

enum PadButton : unsigned {
    PadUp = 1u << 0,
    PadDown = 1u << 1,
    PadLeft = 1u << 2,
    PadRight = 1u << 3,
    PadSouth = 1u << 4,
    PadWest = 1u << 5,
    PadEast = 1u << 6,
    PadNorth = 1u << 7,
    PadStart = 1u << 8,
    PadBack = 1u << 9,
    PadLB = 1u << 10,
    PadRB = 1u << 11,
    PadLT = 1u << 12,
    PadRT = 1u << 13,
    PadL3 = 1u << 14,
    PadR3 = 1u << 15,
    PadStickUp = 1u << 16,
    PadStickDown = 1u << 17,
    PadStickLeft = 1u << 18,
    PadStickRight = 1u << 19,
};

struct GamepadState {
    unsigned buttons{};
    int x{};  // Signed 16-bit range, positive right.
    int y{};  // Signed 16-bit range, positive down.
    int lt{}; // 0..32767 analog left trigger.
    int rt{}; // 0..32767 analog right trigger.
    int profile{}; // GexControllerProfile; zero retains the shared desktop bindings.

    bool skip_pressed() const {
        return (buttons & (PadSouth | PadWest | PadEast | PadNorth | PadStart | PadBack | PadLB | PadRB | PadLT |
                           PadRT)) != 0;
    }
};

class GamepadActions {
  public:
    void merge(std::optional<GamepadState> state, bool sample_primary, InputFrame &frame, bool active_only = false);
    void disconnect();

  private:
    unsigned previous{};
    bool disconnect_pending{};
    bool awaiting_replacement{};
};

void apply_pause_input(InputFrame &frame);

} // namespace gex
