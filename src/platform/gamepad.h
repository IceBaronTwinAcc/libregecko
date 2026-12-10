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
    PadRun = 1u << 8,
    PadAltLash = 1u << 9,
    PadStart = 1u << 10,
    PadBack = 1u << 11,
};

struct GamepadState {
    unsigned buttons{};
    int x{}; // Signed 16-bit range, positive right.
    int y{}; // Signed 16-bit range, positive down.

    bool skip_pressed() const {
        return (buttons & (PadSouth | PadWest | PadEast | PadNorth | PadStart | PadBack)) != 0;
    }
};

class GamepadActions {
  public:
    void merge(std::optional<GamepadState> state, bool sample_primary, InputFrame &frame);
    void disconnect();

  private:
    unsigned previous{};
    bool disconnect_pending{};
    bool awaiting_replacement{};
};

void apply_pause_input(InputFrame &frame);

} // namespace gex
