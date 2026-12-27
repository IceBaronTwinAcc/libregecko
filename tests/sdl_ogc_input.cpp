#include "input.h"
#include "gex/game/settings.h"

#include <cstdio>
#include <utility>

namespace {

#if SDL_VERSION_ATLEAST(2, 24, 0)
class VirtualController {
  public:
    explicit VirtualController(Uint16 product, const char *name = "OGC input fixture", bool wiiu = false) {
        SDL_VirtualJoystickDesc desc{};
        desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.naxes = wiiu ? 4 : 6;
        desc.nbuttons = wiiu ? 16 : 15;
        desc.nhats = wiiu ? 0 : 1;
        desc.vendor_id = 0x057e;
        desc.product_id = product;
        desc.name = name;
        const int index = SDL_JoystickAttachVirtualEx(&desc);
        if (index >= 0)
            joystick = SDL_JoystickOpen(index);
    }
    ~VirtualController() {
        detach();
        SDL_JoystickClose(joystick);
    }
    void detach() {
        if (!joystick || !SDL_JoystickGetAttached(joystick))
            return;
        for (int i = 0; i < SDL_NumJoysticks(); ++i)
            if (SDL_JoystickGetDeviceInstanceID(i) == SDL_JoystickInstanceID(joystick)) {
                SDL_JoystickDetachVirtual(i);
                return;
            }
    }
    bool button(int index, bool pressed) {
        return joystick && SDL_JoystickSetVirtualButton(joystick, index, pressed) == 0;
    }
    bool axis(int index, Sint16 position) {
        return joystick && SDL_JoystickSetVirtualAxis(joystick, index, position) == 0;
    }
    bool hat(Uint8 position) {
        return joystick && SDL_JoystickSetVirtualHat(joystick, 0, position) == 0;
    }
    SDL_Joystick *joystick{};
};

#ifdef GEX_TEST_WIIU_INPUT
bool test_input() {
    using gex::Action;
    using gex::action;
    auto *settings = gex_settings_mut();
    gex_input_bindings_set_defaults(&settings->bindings);
    auto *remote = gex_settings_controller_bindings_mut(GEX_CONTROLLER_WII_NUNCHUK);
    gex_input_bindings_set_defaults(remote);
    gex_input_bindings_set_controller_preset(remote, GEX_CONTROLLER_WII_NUNCHUK, GEX_PAD_PRESET_DEFAULT);
    remote->pad_trigger_threshold = 100;
    settings->pause_on_controller_disconnect = 0;
    gex::Keyboard keyboard;
    keyboard.focus(true);
    gex::SdlInputBackend input(keyboard, false, true);
    if (!input.init())
        return false;
    VirtualController gamepad(0x1201, "WiiU Gamepad", true);
    VirtualController nunchuk(0x1202, "Wii Remote #1 and Nunchuk", true);
    if (!gamepad.joystick || !nunchuk.joystick)
        return false;
    const auto poll = [&] {
        input.pump();
        return input.poll(true);
    };
    bool ok = true;
    const auto check = [&](bool condition, const char *name) {
        if (!condition)
            std::fprintf(stderr, "Wii U SDL input failed: %s\n", name);
        ok &= condition;
    };
    poll();
    for (const auto &entry :
         {std::pair<int, Action>{0, Action::Lash}, {1, Action::Jump}, {2, Action::Run}, {3, Action::Whip}}) {
        gamepad.button(entry.first, true);
        const auto frame = poll();
        check(frame.primary == action(entry.second), "swapped gameplay face buttons");
        check(frame.character == (entry.first == 0 ? '\r' : entry.first == 1 ? 0x1b : 0), "unchanged A/B menu buttons");
        check(gex_input_controller_profile() == GEX_CONTROLLER_SHARED, "idle Nunchuk does not steal active profile");
        gamepad.button(entry.first, false);
        poll();
    }
    for (const auto &entry :
         {std::pair<int, Action>{0, Action::Jump}, {1, Action::Run}, {2, Action::Whip}, {3, Action::Lash}}) {
        nunchuk.button(entry.first, true);
        const auto frame = poll();
        check(frame.primary == action(entry.second), "Wii-compatible A/B/Z/C gameplay");
        check(frame.character == (entry.first == 0   ? '\r'
                                  : entry.first == 1 ? 0x1b
                                                     : 0),
              "Wii-compatible A/B menu controls");
        check(gex_input_controller_profile() == GEX_CONTROLLER_WII_NUNCHUK, "active Nunchuk profile");
        check(input.skip_pressed(), "Nunchuk can skip movies with GamePad connected");
        check(gex_input_get_live_actions(GEX_INPUT_DEVICE_CONTROLLER) != 0, "empty slots preserve live telemetry");
        nunchuk.button(entry.first, false);
        poll();
    }
    check(gex_input_get_live_actions(GEX_INPUT_DEVICE_CONTROLLER) == 0, "released inputs clear live actions");
    nunchuk.button(13, true);
    auto frame = poll();
    check(frame.primary == action(Action::Up) && frame.direction == gex::MenuDirection::Up, "Nunchuk D-pad");
    nunchuk.button(13, false);
    poll();
    nunchuk.axis(1, -25000);
    frame = poll();
    check(frame.primary == action(Action::Up) && frame.direction == gex::MenuDirection::Up, "Nunchuk stick");
    nunchuk.axis(1, 0);
    poll();

    std::uint32_t captured{};
    gex_input_capture_controller(GEX_CONTROLLER_SHARED);
    nunchuk.button(3, true);
    poll();
    check(!gex_input_capture_poll(&captured), "Controller capture excludes Nunchuk");
    nunchuk.button(3, false);
    poll();
    gamepad.button(2, true);
    poll();
    check(gex_input_capture_poll(&captured) && captured == GEX_PAD_WEST, "Controller capture accepts GamePad");
    gex_input_capture_cancel();
    gamepad.button(2, false);
    poll();
    gex_input_capture_controller(GEX_CONTROLLER_WII_NUNCHUK);
    gamepad.button(0, true);
    poll();
    check(!gex_input_capture_poll(&captured), "Nunchuk capture excludes GamePad");
    gamepad.button(0, false);
    poll();
    nunchuk.button(2, true);
    poll();
    check(gex_input_capture_poll(&captured) && captured == GEX_PAD_LT, "Nunchuk Z capture ignores analog threshold");
    gex_input_capture_cancel();
    nunchuk.button(2, false);
    poll();
    check(gex_input_bindings_apply(remote, GEX_INPUT_DEVICE_CONTROLLER, GEX_BIND_JUMP, 0, GEX_PAD_RB,
                                   GEX_OVERLAP_REPLACE),
          "independent Nunchuk remapping");
    nunchuk.button(7, true);
    check(poll().primary == action(Action::Jump), "Nunchuk custom binding");
    nunchuk.button(7, false);
    poll();
    gamepad.button(1, true);
    check(poll().primary == action(Action::Jump), "Nunchuk edits preserve Controller bindings");
    gamepad.button(1, false);
    poll();
    VirtualController pro(0x1203, "WiiU Pro Controller #2", true);
    poll();
    pro.button(1, true);
    check(poll().primary == action(Action::Jump) && gex_input_controller_profile() == GEX_CONTROLLER_SHARED,
          "other controllers share bindings while GamePad remains connected");
    pro.button(1, false);
    poll();
    nunchuk.button(1, true);
    poll();
    gamepad.detach();
    frame = poll();
    check(frame.primary == action(Action::Run) && !frame.character &&
              gex_input_controller_profile() == GEX_CONTROLLER_WII_NUNCHUK,
          "device removal reindexes without phantom menu presses");
    nunchuk.button(1, false);
    poll();
    nunchuk.button(0, true);
    check(poll().character == '\r', "Nunchuk accepts new menu press after reindex");
    nunchuk.button(0, false);
    poll();
    return ok;
}
#else
bool test_input() {
    using gex::Action;
    using gex::action;
    auto *settings = gex_settings_mut();
    gex_input_bindings_set_defaults(&settings->bindings);
    for (int profile = 1; profile < GEX_CONTROLLER_PROFILE_COUNT; ++profile) {
        auto *bindings = gex_settings_controller_bindings_mut(profile);
        gex_input_bindings_set_defaults(bindings);
        gex_input_bindings_set_controller_preset(bindings, profile, GEX_PAD_PRESET_DEFAULT);
    }
    settings->pause_on_controller_disconnect = 0;
    gex::Keyboard keyboard;
    keyboard.focus(true);
    SDL_setenv("SDL_WII_JOYSTICK_SPLIT", "1", 1);
    SDL_setenv("SDL_WII_JOYSTICK_SIDEWAYS", "1", 1);
    SDL_SetHintWithPriority(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "1", SDL_HINT_OVERRIDE);
    gex::SdlInputBackend input(keyboard, true);
    if (!input.init())
        return false;
    const auto poll = [&] {
        input.pump();
        return input.poll(true);
    };
    VirtualController gc(0x0100);
    if (!gc.joystick)
        return false;
    bool ok = true;
    auto check = [&](bool condition, const char *name) {
        if (!condition)
            std::fprintf(stderr, "OGC SDL input failed: %s\n", name);
        ok &= condition;
    };
    auto frame = poll();
    check(!frame.primary && SDL_WasInit(SDL_INIT_VIDEO) == 0, "windowless neutral triggers");
    check(!SDL_GetHintBoolean(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, SDL_TRUE), "motion axes disabled");
    SDL_Event event{};
    event.type = SDL_KEYDOWN;
    event.key.keysym.sym = SDLK_x;
    SDL_PushEvent(&event);
    check(poll().primary == action(Action::Jump), "shared keyboard translation without video");
    keyboard.character('x');
    event.type = SDL_APP_WILLENTERBACKGROUND;
    check(input.handle_app_event(event) && !keyboard.focused() && !input.poll(true).primary,
          "suspension immediately clears held input");
    event.type = SDL_APP_DIDENTERBACKGROUND;
    check(!input.handle_app_event(event) && !keyboard.focused(), "worker background event leaves focus unchanged");
    event.type = SDL_APP_DIDENTERFOREGROUND;
    check(input.handle_app_event(event) && keyboard.focused() && !input.poll(true).primary &&
              !input.poll(true).character,
          "resume restores focus without stale keys or text");
    event.type = SDL_KEYUP;
    SDL_PushEvent(&event);
    poll();
    gc.button(0, true);
    frame = poll();
    check(frame.primary == action(Action::Jump) && input.skip_pressed(), "GameCube A");
    gc.button(0, false);
    gc.axis(5, 30000);
    check(poll().primary == action(Action::Run), "GameCube positive-half R trigger");
    gc.axis(5, 0);
    gc.button(1, true);
    check(poll().primary == action(Action::Whip), "GameCube B");
    gc.button(1, false);
    poll();

    VirtualController spare(0x0200);
    spare.button(0, true);
    frame = poll();
    GexJoystickState legacy{};
    check(!frame.primary && input.read_joystick(1, &legacy) && legacy.buttons == 2,
          "legacy slot one does not become primary");
    VirtualController nunchuk(0x0502);
    poll();
    check(gex_input_controller_profile() == GEX_CONTROLLER_WII_NUNCHUK, "remote priority in slot zero");
    nunchuk.button(0, true);
    check(poll().primary == action(Action::Jump), "Nunchuk A");
    nunchuk.button(0, false);
    poll();
    gex_settings_controller_bindings_mut(GEX_CONTROLLER_WII_NUNCHUK)->pad_trigger_threshold = 100;
    nunchuk.button(1, true);
    check(poll().primary == action(Action::Run), "digital Nunchuk B ignores analog trigger threshold");
    check(input.read_joystick(0, &legacy) && legacy.buttons == 0, "Nunchuk legacy digital trigger semantics");
    nunchuk.button(1, false);
    nunchuk.button(7, true);
    check(poll().primary == action(Action::Whip), "digital Nunchuk Z");
    nunchuk.button(7, false);
    poll();
    gex_input_capture_controller(GEX_CONTROLLER_WII_NUNCHUK);
    nunchuk.hat(SDL_HAT_UP);
    poll();
    std::uint32_t captured{};
    check(gex_input_capture_poll(&captured) && captured == GEX_PAD_UP, "Nunchuk physical D-pad capture");
    gex_input_capture_cancel();
    nunchuk.hat(SDL_HAT_CENTERED);
    poll();
    gex_input_capture_controller(GEX_CONTROLLER_WII_NUNCHUK);
    nunchuk.axis(1, -25000);
    poll();
    check(gex_input_capture_poll(&captured) && captured == GEX_PAD_STICK_UP, "independent Nunchuk stick capture");
    gex_input_capture_cancel();
    auto *bindings = gex_settings_controller_bindings_mut(GEX_CONTROLLER_WII_NUNCHUK);
    gex_input_bindings_apply(bindings, GEX_INPUT_DEVICE_CONTROLLER, GEX_BIND_JUMP, 1, GEX_PAD_STICK_UP,
                             GEX_OVERLAP_REPLACE);
    check(poll().primary == action(Action::Jump), "Nunchuk stick remapping");
    nunchuk.axis(1, 0);
    nunchuk.hat(SDL_HAT_UP);
    check(poll().primary == action(Action::Up), "D-pad unaffected by stick remapping");
    nunchuk.detach();
    gc.button(0, true);
    frame = poll();
    check(gex_input_controller_profile() == GEX_CONTROLLER_GAMECUBE && !frame.character,
          "replacement-held button suppresses menu edge");
    gc.button(0, false);
    poll();
    gc.button(0, true);
    check(poll().character == '\r', "replacement accepts a new press");
    gc.button(0, false);
    poll();

    VirtualController remote(0x0501);
    poll();
    remote.hat(SDL_HAT_UP);
    check(poll().primary == action(Action::Left), "sideways remote D-pad");
    remote.hat(SDL_HAT_CENTERED);
    remote.button(3, true);
    check(poll().primary == action(Action::Jump), "sideways remote 2");
    remote.button(3, false);
    remote.detach();
    poll();
    VirtualController classic(0x0503);
    poll();
    check(gex_input_controller_profile() == GEX_CONTROLLER_WII_CLASSIC, "Classic profile");
    classic.button(1, true);
    check(poll().primary == action(Action::Jump), "Classic B");
    classic.button(1, false);
    gex_settings_controller_bindings_mut(GEX_CONTROLLER_WII_CLASSIC)->pad_trigger_threshold = 100;
    classic.axis(4, 30000);
    check(!poll().primary, "Classic analog shoulder does not replace full L");
    classic.button(11, true);
    check(poll().primary == action(Action::Lash), "Classic digital full L");
    classic.button(11, false);
    poll();
    gc.button(6, true);
    gc.button(7, true);
    check(!input.pump(), "GameCube Z+Start exits even with a remote selected");

    gc.button(6, false);
    gc.button(7, false);
    gex::SdlInputBackend home(keyboard, true);
    check(home.init(), "second windowless input initialization");
    check(home.pump(), "exit combination released");
    classic.button(6, true);
    check(!home.pump(), "Home exits");
    gex::SdlInputBackend quit(keyboard);
    check(quit.init(), "ordinary shared input initialization");
    event.type = SDL_QUIT;
    SDL_PushEvent(&event);
    check(!quit.pump(), "windowless quit event");
    return ok;
}
#endif
#endif

} // namespace

int main() {
#if SDL_VERSION_ATLEAST(2, 24, 0)
    SDL_SetMainReady();
    const bool ok = test_input();
    SDL_Quit();
    return ok ? 0 : 1;
#else
    return 77;
#endif
}
