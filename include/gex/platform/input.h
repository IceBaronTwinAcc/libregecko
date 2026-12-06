#pragma once

#include <cstdint>

struct GexJoystickState {
    std::uint32_t x{};
    std::uint32_t y{};
    std::uint32_t buttons{};
};

namespace gex {

enum class Action : unsigned {
    Up,
    Down,
    Left,
    Right,
    Jump,
    Whip,
    Lash,
    Run,
    AlternateLash,
    // Leftover 3DO/PS1 pause bit (drives ProcessPaused() black-screen loop, not vanilla PC pause).
    LegacyConsolePause,
    Exit,
};

enum class MenuDirection : unsigned { None, Left, Right, Up, Down };

constexpr std::uint32_t action(Action value) {
    return 1u << static_cast<unsigned>(value);
}

struct InputFrame {
    std::uint32_t primary{};
    std::uint32_t secondary{};
    unsigned char character{};
    MenuDirection direction{MenuDirection::None};
    bool focused{true};
};

class InputBackend {
  public:
    virtual ~InputBackend() = default;
    virtual InputFrame poll(bool sample_primary) = 0;
    virtual bool read_joystick(unsigned id, GexJoystickState *state) {
        (void)id;
        (void)state;
        return false;
    }
    virtual void set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) {
        (void)id;
        (void)intensity;
        (void)duration_ms;
    }
};

// The caller owns the backend and must unbind it before destruction.
void bind_input_backend(InputBackend *backend);
InputBackend *active_input_backend();

} // namespace gex

extern "C" {
void gex_read_actions(gex::InputFrame *frame, bool sample_primary);
bool gex_read_joystick(unsigned id, GexJoystickState *state);
bool gex_platform_read_joystick(unsigned id, GexJoystickState *state);
}
