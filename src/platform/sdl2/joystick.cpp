#include "gamepad.h"

#include <cstdio>

namespace gex {

SdlGamepad::~SdlGamepad() {
    if (controller)
        SDL_GameControllerClose(controller);
    if (initialized)
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

void SdlGamepad::init() {
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "GEX SDL2 controller initialization failed: %s\n", SDL_GetError());
        return;
    }
    initialized = true;
    refresh();
}

bool SdlGamepad::connected() const {
    return controller && SDL_GameControllerGetAttached(controller);
}

void SdlGamepad::refresh() {
    if (!initialized || connected())
        return;
    if (controller) {
        SDL_GameControllerClose(controller);
        controller = nullptr;
        actions.disconnect();
    }
    const int count = SDL_NumJoysticks();
    for (int i = 0; i < count; ++i) {
#ifdef GEX_WIIU
        // The official Wii U driver exposes a shared button layout, but no SDL controller mapping.
        if (!SDL_IsGameController(i)) {
            char guid[33]{}, mapping[512]{};
            const char *name = SDL_JoystickNameForIndex(i);
            if (!name)
                continue;
            SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
            std::snprintf(mapping, sizeof(mapping),
                          "%s,%s,a:b0,b:b1,x:b2,y:b3,leftstick:b4,rightstick:b5,"
                          "leftshoulder:b6,rightshoulder:b7,lefttrigger:b8,righttrigger:b9,"
                          "start:b10,back:b11,dpleft:b12,dpup:b13,dpright:b14,dpdown:b15,"
                          "leftx:a0,lefty:a1,rightx:a2,righty:a3,",
                          guid, name);
            SDL_GameControllerAddMapping(mapping);
        }
#endif
        if (!SDL_IsGameController(i))
            continue;
        controller = SDL_GameControllerOpen(i);
        if (controller)
            return;
        std::fprintf(stderr, "GEX SDL2 could not open controller %d: %s\n", i, SDL_GetError());
    }
}

bool SdlGamepad::handle_event(const SDL_Event &event) {
    if (event.type != SDL_CONTROLLERDEVICEADDED && event.type != SDL_CONTROLLERDEVICEREMOVED &&
        event.type != SDL_CONTROLLERDEVICEREMAPPED
#ifdef GEX_WIIU
        && event.type != SDL_JOYDEVICEADDED && event.type != SDL_JOYDEVICEREMOVED
#endif
    )
        return false;
    refresh();
    return true;
}

std::optional<GamepadState> SdlGamepad::read() const {
    if (!connected())
        return {};
    constexpr struct {
        SDL_GameControllerButton native;
        PadButton mapped;
    } bindings[] = {{SDL_CONTROLLER_BUTTON_DPAD_UP, PadUp},
                    {SDL_CONTROLLER_BUTTON_DPAD_DOWN, PadDown},
                    {SDL_CONTROLLER_BUTTON_DPAD_LEFT, PadLeft},
                    {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PadRight},
                    {SDL_CONTROLLER_BUTTON_A, PadSouth},
                    {SDL_CONTROLLER_BUTTON_X, PadWest},
                    {SDL_CONTROLLER_BUTTON_B, PadEast},
                    {SDL_CONTROLLER_BUTTON_Y, PadNorth},
                    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PadLB},
                    {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PadRB},
                    {SDL_CONTROLLER_BUTTON_LEFTSTICK, PadL3},
                    {SDL_CONTROLLER_BUTTON_RIGHTSTICK, PadR3},
                    {SDL_CONTROLLER_BUTTON_START, PadStart},
                    {SDL_CONTROLLER_BUTTON_BACK, PadBack}};
    GamepadState state{};
    for (const auto &binding : bindings)
        if (SDL_GameControllerGetButton(controller, binding.native))
            state.buttons |= binding.mapped;
    state.x = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
    state.y = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
    state.lt = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    state.rt = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    return state;
}

} // namespace gex

extern "C" bool gex_platform_read_joystick(unsigned, GexJoystickState *) {
    return false;
}
