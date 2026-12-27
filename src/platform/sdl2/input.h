#pragma once

#include "gamepad.h"
#include "gex/game/input_bindings.h"
#include "gex/platform/video.h"

#include <array>

namespace gex {

class SdlInputBackend final : public InputBackend {
  public:
#ifdef GEX_WIIU
    static constexpr bool native_wiiu = true;
#else
    static constexpr bool native_wiiu = false;
#endif
    explicit SdlInputBackend(Keyboard &keyboard, bool ogc = false, bool wiiu = native_wiiu)
        : keyboard_(keyboard), ogc(ogc), wiiu(wiiu),
          gamepads{{SdlGamepad(0, ogc, true, wiiu), SdlGamepad(1, ogc, true, wiiu), SdlGamepad(2, ogc, true, wiiu),
                    SdlGamepad(3, ogc, true, wiiu), SdlGamepad(4, ogc, true, wiiu)}},
          gamecube_exit(0, ogc, false) {}

    bool init();
    bool handle_controller_event(const SDL_Event &event);
    bool handle_app_event(const SDL_Event &event);
    bool handle_event(const SDL_Event &event);
    bool pump();
    bool skip_pressed() const {
        if (!keyboard_.focused())
            return false;
        for (unsigned i = 0; i < (wiiu ? gamepads.size() : 1); ++i)
            if (gamepads[i].skip_pressed())
                return true;
        return false;
    }
    InputFrame poll(bool sample_primary) override;
    void merge(bool sample_primary, InputFrame &frame) {
        if (wiiu) {
            gex_input_set_live_stick(0, 0);
            gex_input_set_live_actions(GEX_INPUT_DEVICE_CONTROLLER, 0);
            for (auto &pad : gamepads)
                pad.merge(sample_primary, frame, true);
        } else {
            gamepads[0].merge(sample_primary, frame);
        }
    }
    bool read_joystick(unsigned id, GexJoystickState *state) override;
    void set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) override;

  private:
    Keyboard &keyboard_;
    bool ogc{}, wiiu{}, open{true};
    unsigned controller_count() const {
        return ogc ? 4 : (wiiu ? gamepads.size() : 1);
    }
    std::array<SdlGamepad, 5> gamepads;
    SdlGamepad gamecube_exit;
};

} // namespace gex
