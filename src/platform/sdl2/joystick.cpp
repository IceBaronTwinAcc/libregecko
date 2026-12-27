#include "gamepad.h"
#include "ogc_gamepad.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace gex {

SdlGamepad::~SdlGamepad() {
    if (controller)
        SDL_GameControllerClose(controller);
    if (initialized)
        SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

bool SdlGamepad::init() {
    if (initialized)
        return true;
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        std::fprintf(stderr, "GEX SDL2 controller initialization failed: %s\n", SDL_GetError());
        return false;
    }
    initialized = true;
    refresh();
    return true;
}

bool SdlGamepad::connected() const {
    return controller && SDL_GameControllerGetAttached(controller);
}

void SdlGamepad::refresh() {
    if (!initialized || (!ogc && !wiiu && connected()))
        return;
    if (controller && !connected()) {
        SDL_GameControllerClose(controller);
        controller = nullptr;
        actions.disconnect();
    }
    const int count = SDL_NumJoysticks();
    int selected = -1, selected_priority = 0, selected_profile = GEX_CONTROLLER_SHARED;
    unsigned wiiu_slot = 0;
    for (int i = 0; i < count; ++i) {
        int priority = 1;
        int candidate_profile = GEX_CONTROLLER_SHARED;
        if (ogc) {
            const auto device = sdl::ogc_controller(SDL_JoystickGetDeviceVendor(i), SDL_JoystickGetDeviceProduct(i));
            if (device.kind == sdl::OgcControllerKind::None || device.slot != slot ||
                (!prefer_remote && device.kind != sdl::OgcControllerKind::GameCube))
                continue;
            char guid[33]{}, mapping[1024]{};
            SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
            std::snprintf(mapping, sizeof(mapping), "%s,%s,%s", guid, SDL_JoystickNameForIndex(i), device.mapping());
            char *existing = SDL_GameControllerMappingForGUID(SDL_JoystickGetDeviceGUID(i));
            const bool same = existing && std::strncmp(existing, mapping, std::strlen(mapping)) == 0;
            SDL_free(existing);
            if (!same)
                SDL_GameControllerAddMapping(mapping);
            priority = device.kind == sdl::OgcControllerKind::GameCube ? 1 : 2;
            candidate_profile = device.profile();
        }
        // The official Wii U driver exposes raw buttons without SDL controller mappings.
        const char *name = SDL_JoystickNameForIndex(i);
        const bool nunchuk =
            wiiu && name && std::strncmp(name, "Wii Remote #", 12) == 0 && std::strstr(name, " and Nunchuk");
        if (wiiu && (nunchuk || !SDL_IsGameController(i))) {
            char guid[33]{}, mapping[512]{};
            if (!name)
                continue;
            SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i), guid, sizeof(guid));
            const char *buttons =
                nunchuk ? "a:b0,leftshoulder:b3,rightshoulder:b7,lefttrigger:b2,righttrigger:b1,"
                          "start:b10,back:b11,dpleft:b12,dpup:b13,dpright:b14,dpdown:b15,leftx:a0,lefty:a1,"
                        : "a:b0,b:b1,x:b2,y:b3,leftstick:b4,rightstick:b5,"
                          "leftshoulder:b6,rightshoulder:b7,lefttrigger:b8,righttrigger:b9,"
                          "start:b10,back:b11,dpleft:b12,dpup:b13,dpright:b14,dpdown:b15,"
                          "leftx:a0,lefty:a1,rightx:a2,righty:a3,";
            // All Wii U Nunchuks share a GUID despite their channel-specific joystick names.
            std::snprintf(mapping, sizeof(mapping), "%s,%s,%s", guid, nunchuk ? "Nunchuck" : name, buttons);
            char *existing = SDL_GameControllerMappingForGUID(SDL_JoystickGetDeviceGUID(i));
            const bool same = existing && std::strncmp(existing, mapping, std::strlen(mapping)) == 0;
            SDL_free(existing);
            if (!same)
                SDL_GameControllerAddMapping(mapping);
        }
        if (nunchuk)
            candidate_profile = GEX_CONTROLLER_WII_NUNCHUK;
        if (!SDL_IsGameController(i))
            continue;
        if (wiiu) {
            if (wiiu_slot++ == slot) {
                selected = i;
                selected_profile = candidate_profile;
                break;
            }
        } else if (!ogc) {
            controller = SDL_GameControllerOpen(i);
            if (controller)
                return;
            std::fprintf(stderr, "GEX SDL2 could not open controller %d: %s\n", i, SDL_GetError());
            continue;
        } else if (priority > selected_priority) {
            selected = i;
            selected_priority = priority;
            selected_profile = candidate_profile;
        }
    }
    if (selected >= 0 && controller &&
        SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller)) == SDL_JoystickGetDeviceInstanceID(selected))
        return;
    if (controller) {
        SDL_GameControllerClose(controller);
        controller = nullptr;
        actions.disconnect();
    }
    profile = selected_profile;
    if (selected >= 0) {
        controller = SDL_GameControllerOpen(selected);
        if (!controller)
            std::fprintf(stderr, "GEX SDL2 could not open controller %d: %s\n", selected, SDL_GetError());
    }
}

bool SdlGamepad::handle_event(const SDL_Event &event) {
    const bool handle_joysticks = ogc || wiiu;
    if (event.type != SDL_CONTROLLERDEVICEADDED && event.type != SDL_CONTROLLERDEVICEREMOVED &&
        event.type != SDL_CONTROLLERDEVICEREMAPPED &&
        !(handle_joysticks && (event.type == SDL_JOYDEVICEADDED || event.type == SDL_JOYDEVICEREMOVED)))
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
    } bindings[] = {{SDL_CONTROLLER_BUTTON_DPAD_UP, PadUp},      {SDL_CONTROLLER_BUTTON_DPAD_DOWN, PadDown},
                    {SDL_CONTROLLER_BUTTON_DPAD_LEFT, PadLeft},  {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PadRight},
                    {SDL_CONTROLLER_BUTTON_A, PadSouth},         {SDL_CONTROLLER_BUTTON_X, PadWest},
                    {SDL_CONTROLLER_BUTTON_B, PadEast},          {SDL_CONTROLLER_BUTTON_Y, PadNorth},
                    {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PadLB}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PadRB},
                    {SDL_CONTROLLER_BUTTON_LEFTSTICK, PadL3},    {SDL_CONTROLLER_BUTTON_RIGHTSTICK, PadR3},
                    {SDL_CONTROLLER_BUTTON_START, PadStart},     {SDL_CONTROLLER_BUTTON_BACK, PadBack}};
    GamepadState state{};
    state.profile = profile;
    for (const auto &binding : bindings)
        if (SDL_GameControllerGetButton(controller, binding.native))
            state.buttons |= binding.mapped;
    state.x = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTX);
    state.y = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_LEFTY);
    state.lt = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
    state.rt = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
    if ((ogc && profile != GEX_CONTROLLER_GAMECUBE) || (wiiu && profile == GEX_CONTROLLER_WII_NUNCHUK)) {
        if (state.lt > 0)
            state.buttons |= PadLT;
        if (state.rt > 0)
            state.buttons |= PadRT;
        state.lt = state.rt = 0;
    }
    return state;
}

bool SdlGamepad::exit_pressed() const {
    if (!ogc || !connected())
        return false;
    if (profile == GEX_CONTROLLER_GAMECUBE)
        return SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) &&
               SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_START);
    return SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_GUIDE);
}

void SdlGamepad::set_rumble(float intensity, std::uint32_t duration_ms) {
    if (connected()) {
        const auto power = static_cast<Uint16>(std::clamp(intensity, 0.0f, 1.0f) * 65535);
        SDL_GameControllerRumble(controller, power, power, duration_ms);
    }
}

} // namespace gex

extern "C" bool gex_platform_read_joystick(unsigned id, GexJoystickState *state) {
    if (auto *input = gex::active_input_backend())
        return input->read_joystick(id, state);
    return false;
}
