#include "wii_platform.h"
#include "gex/game/input_bindings.h"

#include <gccore.h>
#ifdef GEX_WII
#include <wiiuse/wpad.h>
#endif

#include <algorithm>
#include <cmath>

namespace {

u32 gamecube_connected{};

#ifdef GEX_WII
void stick(gex::GamepadState &pad, const joystick_t &stick) {
    constexpr float radians = 3.14159265358979323846f / 180;
    const float magnitude = std::clamp(stick.mag, 0.0f, 1.0f) * 32767;
    pad.x = static_cast<int>(std::sin(stick.ang * radians) * magnitude);
    pad.y = -static_cast<int>(std::cos(stick.ang * radians) * magnitude);
}
#endif

} // namespace

bool gex::wii::scan_controllers() {
#ifdef GEX_WII
    WPAD_ScanPads();
#endif
    gamecube_connected = PAD_ScanPads();
    if (
#ifdef GEX_WII
        (WPAD_ButtonsDown(0) & (WPAD_BUTTON_HOME | WPAD_CLASSIC_BUTTON_HOME)) ||
#endif
        (PAD_ButtonsHeld(0) & (PAD_TRIGGER_Z | PAD_BUTTON_START)) == (PAD_TRIGGER_Z | PAD_BUTTON_START)) {
        gex_post_window_close();
        return false;
    }
    return true;
}

std::optional<gex::GamepadState> gex::wii::read_gamepad(unsigned id) {
    if (id >= 4)
        return std::nullopt;
    GamepadState pad;
#ifdef GEX_WII
    u32 type;
    if (WPAD_Probe(id, &type) == WPAD_ERR_NONE) {
        const auto buttons = WPAD_ButtonsHeld(id);
        expansion_t expansion{};
        WPAD_Expansion(id, &expansion);
        if (type == WPAD_EXP_CLASSIC) {
            pad.profile = GEX_CONTROLLER_WII_CLASSIC;
            constexpr struct {
                unsigned native;
                PadButton mapped;
            } bindings[] = {{WPAD_CLASSIC_BUTTON_UP, PadUp},      {WPAD_CLASSIC_BUTTON_DOWN, PadDown},
                            {WPAD_CLASSIC_BUTTON_LEFT, PadLeft},  {WPAD_CLASSIC_BUTTON_RIGHT, PadRight},
                            {WPAD_CLASSIC_BUTTON_B, PadSouth},    {WPAD_CLASSIC_BUTTON_A, PadEast},
                            {WPAD_CLASSIC_BUTTON_Y, PadWest},     {WPAD_CLASSIC_BUTTON_X, PadNorth},
                            {WPAD_CLASSIC_BUTTON_PLUS, PadStart}, {WPAD_CLASSIC_BUTTON_MINUS, PadBack},
                            {WPAD_CLASSIC_BUTTON_FULL_L, PadLT},  {WPAD_CLASSIC_BUTTON_FULL_R, PadRT},
                            {WPAD_CLASSIC_BUTTON_ZL, PadLB},      {WPAD_CLASSIC_BUTTON_ZR, PadRB}};
            for (const auto &binding : bindings)
                if (buttons & binding.native)
                    pad.buttons |= binding.mapped;
            stick(pad, expansion.classic.ljs);
        } else {
            pad.profile = GEX_CONTROLLER_WII_NUNCHUK;
            const bool nunchuk = type == WPAD_EXP_NUNCHUK;
            if (nunchuk) {
                constexpr struct {
                    unsigned native;
                    PadButton mapped;
                } bindings[] = {{WPAD_BUTTON_UP, PadUp},        {WPAD_BUTTON_DOWN, PadDown},
                                {WPAD_BUTTON_LEFT, PadLeft},    {WPAD_BUTTON_RIGHT, PadRight},
                                {WPAD_BUTTON_A, PadSouth},      {WPAD_BUTTON_B, PadRT},
                                {WPAD_NUNCHUK_BUTTON_C, PadLB}, {WPAD_NUNCHUK_BUTTON_Z, PadLT}};
                for (const auto &binding : bindings)
                    if (buttons & binding.native)
                        pad.buttons |= binding.mapped;
                stick(pad, expansion.nunchuk.js);
            } else {
                if (buttons & WPAD_BUTTON_UP)
                    pad.buttons |= PadLeft;
                if (buttons & WPAD_BUTTON_DOWN)
                    pad.buttons |= PadRight;
                if (buttons & WPAD_BUTTON_LEFT)
                    pad.buttons |= PadDown;
                if (buttons & WPAD_BUTTON_RIGHT)
                    pad.buttons |= PadUp;
                if (buttons & WPAD_BUTTON_2)
                    pad.buttons |= PadSouth;
                if (buttons & WPAD_BUTTON_1)
                    pad.buttons |= PadLT;
                if (buttons & WPAD_BUTTON_B)
                    pad.buttons |= PadRT;
                if (buttons & WPAD_BUTTON_A)
                    pad.buttons |= PadLB;
            }
            if (buttons & WPAD_BUTTON_PLUS)
                pad.buttons |= PadStart;
            if (buttons & WPAD_BUTTON_MINUS)
                pad.buttons |= PadBack;
        }
        return pad;
    }
#endif
    if (!(gamecube_connected & (1u << id)))
        return std::nullopt;
    pad.profile = GEX_CONTROLLER_GAMECUBE;
    const auto buttons = PAD_ButtonsHeld(id);
    constexpr struct {
        unsigned native;
        PadButton mapped;
    } bindings[] = {{PAD_BUTTON_UP, PadUp},       {PAD_BUTTON_DOWN, PadDown}, {PAD_BUTTON_LEFT, PadLeft},
                    {PAD_BUTTON_RIGHT, PadRight}, {PAD_BUTTON_A, PadSouth},   {PAD_BUTTON_B, PadWest},
                    {PAD_BUTTON_X, PadEast},      {PAD_BUTTON_Y, PadNorth},   {PAD_BUTTON_START, PadStart},
                    {PAD_TRIGGER_Z, PadRB}};
    for (const auto &binding : bindings)
        if (buttons & binding.native)
            pad.buttons |= binding.mapped;
    pad.x = PAD_StickX(id) * 256;
    pad.y = -PAD_StickY(id) * 256;
    pad.lt = PAD_TriggerL(id) * 128;
    pad.rt = PAD_TriggerR(id) * 128;
    return pad;
}

gex::InputFrame gex::wii::WiiInputBackend::poll(bool sample_primary) {
    InputFrame frame;
    auto pad = read_gamepad(0);
    if (connected && (!pad || pad->profile != profile))
        actions.disconnect();
    connected = pad.has_value();
    profile = pad ? pad->profile : GEX_CONTROLLER_SHARED;
    actions.merge(pad, sample_primary, frame);
    return frame;
}

bool gex::wii::WiiInputBackend::read_joystick(unsigned id, GexJoystickState *state) {
    const auto pad = read_gamepad(id);
    if (!pad || !state)
        return false;
    state->x = static_cast<unsigned>(std::clamp(pad->x, -32768, 32767) + 32768);
    state->y = static_cast<unsigned>(std::clamp(pad->y, -32768, 32767) + 32768);
    state->buttons = ((pad->buttons & PadEast) ? 1u : 0u) | ((pad->buttons & PadSouth) ? 2u : 0u) |
                     ((pad->buttons & PadWest) ? 4u : 0u) | ((pad->buttons & PadNorth) || pad->rt > 16384 ? 8u : 0u);
    return true;
}

extern "C" bool gex_platform_read_joystick(unsigned id, GexJoystickState *state) {
    if (auto *input = gex::active_input_backend())
        return input->read_joystick(id, state);
    return false;
}
