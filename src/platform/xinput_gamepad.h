#pragma once

#include "gamepad.h"

#include <windows.h>
#include <xinput.h>

#include <algorithm>
#include <chrono>

namespace gex {

class XInputGamepad {
  public:
    void merge(bool sample_primary, InputFrame &frame) {
        actions.merge(read(), sample_primary, frame);
    }
    bool skip_pressed() {
        const auto state = read();
        return state && state->skip_pressed();
    }

  private:
    std::optional<GamepadState> read() {
        using namespace std::chrono;
        XINPUT_STATE state{};
        if (slot < XUSER_MAX_COUNT && XInputGetState(slot, &state) == ERROR_SUCCESS)
            return translate(state.Gamepad);
        if (slot < XUSER_MAX_COUNT) {
            slot = XUSER_MAX_COUNT;
            actions.disconnect();
        } else if (steady_clock::now() < next_scan) {
            return {};
        }
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (XInputGetState(i, &state) == ERROR_SUCCESS) {
                slot = i;
                return translate(state.Gamepad);
            }
        }
        next_scan = steady_clock::now() + milliseconds(250);
        return {};
    }

    static GamepadState translate(const XINPUT_GAMEPAD &pad) {
        constexpr struct {
            WORD native;
            PadButton mapped;
        } bindings[] = {{XINPUT_GAMEPAD_DPAD_UP, PadUp},
                        {XINPUT_GAMEPAD_DPAD_DOWN, PadDown},
                        {XINPUT_GAMEPAD_DPAD_LEFT, PadLeft},
                        {XINPUT_GAMEPAD_DPAD_RIGHT, PadRight},
                        {XINPUT_GAMEPAD_A, PadSouth},
                        {XINPUT_GAMEPAD_X, PadWest},
                        {XINPUT_GAMEPAD_B, PadEast},
                        {XINPUT_GAMEPAD_Y, PadNorth},
                        {XINPUT_GAMEPAD_LEFT_SHOULDER, PadLB},
                        {XINPUT_GAMEPAD_RIGHT_SHOULDER, PadRB},
                        {XINPUT_GAMEPAD_LEFT_THUMB, PadL3},
                        {XINPUT_GAMEPAD_RIGHT_THUMB, PadR3},
                        {XINPUT_GAMEPAD_START, PadStart},
                        {XINPUT_GAMEPAD_BACK, PadBack}};
        GamepadState result{};
        for (const auto &binding : bindings)
            if (pad.wButtons & binding.native)
                result.buttons |= binding.mapped;
        result.x = pad.sThumbLX;
        result.y = std::clamp(-static_cast<int>(pad.sThumbLY), -32768, 32767);
        result.lt = static_cast<int>(pad.bLeftTrigger) * 128;
        result.rt = static_cast<int>(pad.bRightTrigger) * 128;
        return result;
    }

    DWORD slot = XUSER_MAX_COUNT;
    std::chrono::steady_clock::time_point next_scan{};
    GamepadActions actions;
};

} // namespace gex
