#include "gex/platform/video.h"
#include "gex/platform/input.h"
#include "gex/platform/video.h"
#include "gex/game/input_api.h"
#include "../src/platform/gamepad.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/settings.h"

#ifdef GEX_TEST_SDL_GAMEPAD
#include <SDL.h>
#endif

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

extern "C" {
void GXINP_InitPads();
void GXINP_ReadPads();
void input_save_bindings_and_set_defaults();
void input_restore_saved_bindings();
unsigned int read_controller_state(int);
void PostMessageCloseWindow();
extern unsigned char gInputCharacterCode;
extern unsigned char gInputActionButtonBindings[15];
extern int gInputSecondaryButtonState;
extern int gInputActionBits;
extern int gInputMovementFrozen;
extern volatile int gGameMainLoopState;
}

namespace {

class FixtureWindow final : public gex::VideoWindow {
  public:
    bool present(gex::FrameView) override {
        return true;
    }
    bool pump() override {
        return open;
    }

    bool open = true;
};

bool check(unsigned buttons, unsigned char character = 0, int controller = 0) {
    const auto actual = read_controller_state(controller);
    if (actual == buttons && gInputCharacterCode == character)
        return true;
    std::fprintf(stderr, "controller %d: buttons %08x (expected %08x), key %02x (expected %02x)\n", controller, actual,
                 buttons, unsigned(gInputCharacterCode), unsigned(character));
    return false;
}

bool test_input() {
    FixtureWindow window;
    gex::bind_video_window(&window);
    GXINP_InitPads();
    auto &keys = window.keyboard();
    keys.focus(true);
    keys.key(0x25, true);
    keys.key('X', true);
    keys.character('x');
    bool ok = check(0x04000001, 'x');
    ok = check(0x04000001) && ok;
    ok = check(0, 0, 1) && ok;
    gInputMovementFrozen = 1;
    ok = check(0) && ok;
    gInputMovementFrozen = 0;
    keys.key('X', false);
    ok = check(1) && ok;
    keys.focus(false);
    keys.focus(true);
    ok = check(0) && ok;
    keys.key(0x26, true);
    keys.key(0x26, false);
    ok = check(0, 0x26, 1) && ok;
    ok = check(0, 0, 1) && ok;
    keys.key('Z', true);
    keys.character('\r');
    keys.focus(false);
    keys.focus(true);
    ok = check(0) && ok;
    keys.key(0x27, true);
    ok = check(2, 0x27) && ok;
    ok = check(2) && ok;
    window.open = false;
    ok = check(0) && ok;
    gex::bind_video_window(nullptr);
    if (gGameMainLoopState != 2) {
        std::fputs("window closure did not request original game shutdown\n", stderr);
        return false;
    }
    return ok;
}

bool test_actions() {
    class ActionWindow final : public gex::VideoWindow {
      public:
        bool present(gex::FrameView) override {
            return true;
        }
        bool pump() override {
            return true;
        }
        gex::InputFrame read_actions(bool) override {
            return frame;
        }
        gex::InputFrame frame{};
    } window;
    gex::bind_video_window(&window);
    GXINP_InitPads();
    window.frame.primary = gex::action(gex::Action::Left) | gex::action(gex::Action::Jump);
    GXINP_ReadPads();
    auto *input = reinterpret_cast<unsigned char *>(&gInputControllers);
    const bool first = input[0] == 1 && input[0x05] == 1 && input[0x0F] == 1 &&
                       input[0x14] == 1 && *reinterpret_cast<int *>(input + 0x20) == 7 &&
                       gInputSecondaryButtonState == 1 && gInputActionBits == 0x04000001;
    GXINP_ReadPads();
    const bool held = input[0] == 1 && input[0x05] == 1 && !input[0x0F] && !input[0x14];
    window.frame.primary = 0;
    GXINP_ReadPads();
    const bool released = !input[0] && !input[0x05] && !*reinterpret_cast<int *>(input + 0x20) &&
                          !gInputSecondaryButtonState && !gInputActionBits;
    window.frame.primary = gex::action(gex::Action::Left);
    window.frame.secondary = gex::action(gex::Action::Right);
    window.frame.direction = gex::MenuDirection::Down;
    window.frame.character = 'x';
    gInputMovementFrozen = 1;
    const bool frozen = check(2, 'x');
    window.frame.character = 0;
    const bool menu_direction = check(2, 0x28);
    gInputMovementFrozen = 0;
    window.frame.focused = false;
    const bool unfocused = check(0);
    gex::bind_video_window(nullptr);
    if (first && held && released && frozen && menu_direction && unfocused)
        return true;
    std::fputs("recovered pad actions did not preserve gameplay aliases or edge state\n", stderr);
    return false;
}

bool test_menu_bindings() {
    const unsigned char expected_defaults[]{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
    constexpr int configurable[]{4, 5, 6, 8, 9, 12, 13, 14};
    unsigned char remapped[15];
    std::memcpy(remapped, expected_defaults, sizeof(remapped));
    for (int action : configurable)
        remapped[action] = static_cast<unsigned char>(18 - action);
    std::memcpy(gInputActionButtonBindings, remapped, sizeof(remapped));
    input_save_bindings_and_set_defaults();
    const bool reset = std::memcmp(gInputActionButtonBindings, expected_defaults, sizeof(remapped)) == 0;
    input_restore_saved_bindings();
    const bool restored = std::memcmp(gInputActionButtonBindings, remapped, sizeof(remapped)) == 0;
    std::memcpy(gInputActionButtonBindings, expected_defaults, sizeof(remapped));
    if (!reset || !restored)
        std::fputs("recovered menu did not restore custom controller bindings\n", stderr);
    return reset && restored;
}

bool test_window() {
    auto window = gex::VideoWindow::create();
    if (!window)
        return false;
    gex::bind_video_window(window.get());
    GXINP_InitPads();
    const unsigned states[]{0x04000001, 0};
    unsigned phase = 0;
    using namespace std::chrono;
    const auto deadline = steady_clock::now() + seconds(15);
    while (steady_clock::now() < deadline) {
        GXINP_ReadPads();
        const auto buttons = static_cast<unsigned>(gInputActionBits);
        if (gGameMainLoopState == 2)
            break;
        if (phase < 2 && buttons == states[phase]) {
            std::puts(phase++ == 0 ? "pressed" : "released");
            std::fflush(stdout);
        }
        std::this_thread::sleep_for(milliseconds(10));
    }
    gex::bind_video_window(nullptr);
    if (phase == 2 && gGameMainLoopState == 2)
        return true;
    std::fprintf(stderr, "native input did not complete press/release/close (phase %u)\n", phase);
    return false;
}

bool test_posted_close() {
    auto window = gex::VideoWindow::create();
    if (!window)
        return false;
    gex::bind_video_window(window.get());
    GXINP_InitPads();
    PostMessageCloseWindow();
    const bool deferred = gGameMainLoopState != 2;
    GXINP_ReadPads();
    gex::bind_video_window(nullptr);
    if (deferred && gGameMainLoopState == 2)
        return true;
    std::fputs("game-initiated close did not reach the original shutdown flag on the next poll\n", stderr);
    return false;
}

bool test_unavailable_intro_video() {
    volatile int32_t completion = 0;
    if (!gex_queue_intro_video("fixture.avi", &completion) && completion == 0)
        return true;
    std::fputs("unsupported AVI request was queued or marked complete\n", stderr);
    return false;
}

bool test_gamepad_disconnect_pause() {
    gex::GamepadActions pad;
    gex::InputFrame frame{};
    auto &enabled = gex_settings_mut()->pause_on_controller_disconnect;
    const int previous_setting = enabled;
    enabled = 1;
    const auto paused = [] { return gGraphicsRedrawRequested && gMusicPlaybackPaused; };
    const auto playing = [] { return !gGraphicsRedrawRequested && !gMusicPlaybackPaused; };

    gGameLevelFlowState = 1;
    gCurrentLevelIndex = 63;
    pad.disconnect();
    pad.merge(std::nullopt, true, frame);
    bool ok = playing() && !frame.character;

    gCurrentLevelIndex = 55;
    pad.merge(std::nullopt, true, frame);
    ok &= playing();
    pad.merge(gex::GamepadState{}, true, frame);
    pad.disconnect();
    frame.focused = false;
    pad.merge(std::nullopt, false, frame);
    ok &= paused() && !frame.character;

    frame.focused = true;
    pad.merge(gex::GamepadState{gex::PadStart}, true, frame);
    ok &= paused();
    pad.merge(gex::GamepadState{}, true, frame);
    pad.disconnect();
    pad.merge(gex::GamepadState{}, true, frame);
    ok &= paused() && !frame.character;
    pad.merge(gex::GamepadState{gex::PadStart}, true, frame);
    pad.merge(gex::GamepadState{}, true, frame);
    ok &= playing();

    enabled = 0;
    pad.disconnect();
    pad.merge(std::nullopt, true, frame);
    ok &= playing() && !frame.character;
    pad.merge(gex::GamepadState{gex::PadStart}, true, frame);
    ok &= playing() && !frame.character;
    pad.merge(gex::GamepadState{}, true, frame);
    pad.merge(gex::GamepadState{gex::PadStart}, true, frame);
    ok &= paused();
    gex::apply_pause_input(frame);
    ok &= playing();
    enabled = 1;
    pad.merge(std::nullopt, true, frame);
    ok &= playing(); // Toggling back on must not replay the ignored disconnect.
    enabled = previous_setting;

    if (!ok)
        std::fputs("controller disconnect did not preserve gameplay pause and resume behavior\n", stderr);
    return ok;
}

#ifdef GEX_TEST_SDL_GAMEPAD
int test_gamepad() {
#if SDL_VERSION_ATLEAST(2, 0, 14)
    SDL_SetMainReady();
    auto window = gex::VideoWindow::create();
    if (!window)
        return 1;
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        if (SDL_IsGameController(i))
            return 77;
    window->keyboard().focus(true);
    const int index = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                                SDL_CONTROLLER_BUTTON_MAX, 0);
    if (index < 0) {
        std::fprintf(stderr, "virtual controller attach failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Joystick *stick = SDL_JoystickOpen(index);
    if (!stick) {
        SDL_JoystickDetachVirtual(index);
        return 1;
    }
    const auto poll = [&](bool sample = true) {
        window->pump();
        return window->read_actions(sample);
    };
    const auto button = [&](SDL_GameControllerButton b, bool down) {
        return SDL_JoystickSetVirtualButton(stick, b, down) == 0;
    };
    using gex::Action;
    using gex::action;
    using gex::MenuDirection;

    bool ok = button(SDL_CONTROLLER_BUTTON_A, true);
    ok &= SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_LEFTX, -16000) == 0;
    auto frame = poll(false);
    ok &= frame.primary == 0 && frame.direction == MenuDirection::Left && frame.character == '\r';
    frame = poll();
    ok &= frame.primary == (action(Action::Left) | action(Action::Jump)) && frame.direction == MenuDirection::None &&
          !frame.character && window->gamepad_skip_pressed();

    ok &= button(SDL_CONTROLLER_BUTTON_A, false) && button(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, true) &&
          button(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, true);
    ok &= SDL_JoystickSetVirtualAxis(stick, SDL_CONTROLLER_AXIS_LEFTX, 5000) == 0;
    frame = poll();
    ok &= frame.primary == (action(Action::Lash) | action(Action::Run));
    ok &= button(SDL_CONTROLLER_BUTTON_DPAD_UP, true);
    frame = poll();
    ok &= (frame.primary & action(Action::Up)) && frame.direction == MenuDirection::Up;
    ok &= button(SDL_CONTROLLER_BUTTON_DPAD_UP, false);

    gGameLevelFlowState = 1;
    gCurrentLevelIndex = 1;
    ok &= button(SDL_CONTROLLER_BUTTON_START, true);
    poll();
    ok &= gGraphicsRedrawRequested && gMusicPlaybackPaused;
    poll();
    ok &= gGraphicsRedrawRequested && gMusicPlaybackPaused;
    ok &= button(SDL_CONTROLLER_BUTTON_START, false);
    poll();
    ok &= button(SDL_CONTROLLER_BUTTON_START, true);
    poll();
    ok &= !gGraphicsRedrawRequested && !gMusicPlaybackPaused;

    window->keyboard().focus(false);
    ok &= button(SDL_CONTROLLER_BUTTON_BACK, true);
    frame = poll();
    ok &= !frame.focused && !frame.primary && !frame.character && !window->gamepad_skip_pressed();
    window->keyboard().focus(true);
    ok &= !poll().character;
    ok &= button(SDL_CONTROLLER_BUTTON_BACK, false);
    poll(false);
    ok &= button(SDL_CONTROLLER_BUTTON_BACK, true);
    ok &= poll(false).character == 0x1b;

    const int spare = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX,
                                                SDL_CONTROLLER_BUTTON_MAX, 0);
    ok &= spare >= 0;
    if (spare >= 0) {
        poll();
        ok &= SDL_JoystickDetachVirtual(spare) == 0;
        poll();
        ok &= !gGraphicsRedrawRequested && !gMusicPlaybackPaused;
    }

    SDL_JoystickClose(stick);
    ok &= SDL_JoystickDetachVirtual(index) == 0;
    frame = poll();
    ok &= !frame.primary && !frame.character && !window->gamepad_skip_pressed() && gGraphicsRedrawRequested &&
          gMusicPlaybackPaused;
    if (!ok)
        std::fputs("virtual gamepad mapping, pause, focus or disconnect failed\n", stderr);
    return ok ? 0 : 1;
#else
    return 77;
#endif
}
#endif

bool test_input_remapping() {
    GexInputBindings b{};
    gex_input_bindings_set_defaults(&b);
    bool ok = true;

    // Default preset detection and switching
    ok &= gex_input_bindings_detect_pad_preset(&b) == GEX_PAD_PRESET_DEFAULT;
    gex_input_bindings_set_pad_preset(&b, GEX_PAD_PRESET_CLASSIC_3DO);
    ok &= gex_input_bindings_detect_pad_preset(&b) == GEX_PAD_PRESET_CLASSIC_3DO;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_CONTROLLER, GEX_BIND_WHIP, GEX_PAD_EAST) == 1;
    gex_input_bindings_set_pad_preset(&b, GEX_PAD_PRESET_MODERN);
    ok &= gex_input_bindings_detect_pad_preset(&b) == GEX_PAD_PRESET_MODERN;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_CONTROLLER, GEX_BIND_RUN, GEX_PAD_RB) == 1;

    // Scoped overlap: Gameplay vs Menu do not conflict with each other
    gex_input_bindings_set_defaults(&b);
    ok &= gex_input_bindings_find_overlap(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_JUMP, 'Z') == GEX_BIND_WHIP;
    ok &= gex_input_bindings_find_overlap(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM, 'X') == -1;

    // Swap resolution exchanges bindings
    ok &= gex_input_bindings_apply(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_JUMP, 0, 'Z', GEX_OVERLAP_SWAP) == 1;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_JUMP, 'Z') == 1;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_WHIP, 'X') == 1;

    // Replace resolution removes conflicting binding
    ok &= gex_input_bindings_apply(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_LASH, 0, 'X', GEX_OVERLAP_REPLACE) == 1;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_LASH, 'X') == 1;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_WHIP, 'X') == 0;

    // Allow resolution permits overlap
    ok &= gex_input_bindings_apply(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_RUN, 1, 'Z', GEX_OVERLAP_ALLOW) == 1;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_JUMP, 'Z') == 1;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_RUN, 'Z') == 1;

    // Menu Confirm last-binding deletion guard (Requirement #6)
    gex_input_bindings_set_defaults(&b);
    ok &= gex_input_bindings_count(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM) == 2; // Enter, Space
    ok &= gex_input_bindings_remove(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM, 1) == 1;
    ok &= gex_input_bindings_count(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM) == 1;
    ok &= gex_input_bindings_can_remove(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM, 0) == 0;
    ok &= gex_input_bindings_remove(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM, 0) == 0;
    ok &= gex_input_bindings_count(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM) == 1;

    // Replacing the last Menu Confirm binding from an empty slot must be blocked
    ok &= gex_input_bindings_apply(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_BACK, 1, 0x0D, GEX_OVERLAP_REPLACE) ==
          0;
    ok &= gex_input_bindings_has(&b, GEX_INPUT_DEVICE_KEYBOARD, GEX_BIND_MENU_CONFIRM, 0x0D) == 1;

    // Raw capture suppresses normal input and returns the pressed key/button
    gex::Keyboard kb;
    kb.focus(true);
    gex_input_capture_begin(GEX_INPUT_DEVICE_KEYBOARD);
    kb.key('Q', true);
    auto cap_frame = kb.read_actions(true);
    uint32_t captured = 0;
    ok &= cap_frame.primary == 0 && cap_frame.character == 0;
    ok &= gex_input_capture_poll(&captured) == 1 && captured == 'Q';
    ok &= gex_input_capture_active() == 0;

    // Analog deadzone, stick-as-dpad, and trigger threshold
    GexSettings *s = gex_settings_mut();
    const GexInputBindings saved_bindings = s->bindings;
    gex_input_bindings_set_defaults(&s->bindings);
    s->bindings.pad_deadzone = 50;
    s->bindings.pad_trigger_threshold = 60;
    gex::GamepadActions pad;
    gex::InputFrame pf{};
    pf.focused = true;
    pad.merge(gex::GamepadState{0, 12000, 0, 0, 15000}, true, pf); // Below 50% stick & 60% trigger
    ok &= pf.primary == 0;
    pf = {};
    pf.focused = true;
    pad.merge(gex::GamepadState{0, 20000, 0, 0, 25000}, true, pf); // Above 50% stick & 60% trigger
    ok &= (pf.primary & gex::action(gex::Action::Right)) != 0;
    ok &= (pf.primary & gex::action(gex::Action::Run)) != 0;
    s->bindings.pad_stick_as_dpad = 0;
    pf = {};
    pf.focused = true;
    pad.merge(gex::GamepadState{0, 30000, 0, 0, 0}, true, pf);
    ok &= (pf.primary & gex::action(gex::Action::Right)) == 0;
    s->bindings = saved_bindings;

    if (!ok)
        std::fputs("input remapping test failed\n", stderr);
    return ok;
}

bool test_controller_profiles() {
    auto *settings = gex_settings_mut();
    const auto saved = *settings;
    bool ok = true;
    auto *nunchuk = gex_settings_controller_bindings_mut(GEX_CONTROLLER_WII_NUNCHUK);
    gex_input_bindings_set_defaults(nunchuk);
    gex_input_bindings_set_controller_preset(nunchuk, GEX_CONTROLLER_WII_NUNCHUK, GEX_PAD_PRESET_DEFAULT);
    const unsigned buttons[] = {GEX_PAD_UP,    GEX_PAD_DOWN, GEX_PAD_LEFT, GEX_PAD_RIGHT,
                                GEX_PAD_SOUTH, GEX_PAD_RT,   GEX_PAD_LT,   GEX_PAD_LB};
    const gex::Action actions[] = {gex::Action::Up,   gex::Action::Down, gex::Action::Left, gex::Action::Right,
                                   gex::Action::Jump, gex::Action::Run,  gex::Action::Whip, gex::Action::Lash};
    for (unsigned i = 0; i < sizeof(buttons) / sizeof(buttons[0]); ++i) {
        gex::GamepadActions pad;
        gex::InputFrame frame{};
        pad.merge(gex::GamepadState{buttons[i], 0, 0, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, frame);
        ok &= frame.primary == gex::action(actions[i]);
        if (buttons[i] == GEX_PAD_SOUTH)
            ok &= frame.character == '\r';
        if (buttons[i] == GEX_PAD_RT)
            ok &= frame.character == 0x1b;
        if (i < 4)
            ok &= frame.direction != gex::MenuDirection::None;
    }
    gex::GamepadActions stick;
    gex::InputFrame movement{};
    stick.merge(gex::GamepadState{0, 25000, 0, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, movement);
    ok &= movement.primary == gex::action(gex::Action::Right) && movement.direction == gex::MenuDirection::Right;
    ok &= gex_input_bindings_detect_controller_preset(nunchuk, GEX_CONTROLLER_WII_NUNCHUK) == GEX_PAD_PRESET_DEFAULT;
    const int axes[][2] = {{0, -25000}, {0, 25000}, {-25000, 0}, {25000, 0}};
    const uint32_t stick_bits[] = {GEX_PAD_STICK_UP, GEX_PAD_STICK_DOWN, GEX_PAD_STICK_LEFT, GEX_PAD_STICK_RIGHT};
    for (int direction = 0; direction < 4; ++direction) {
        gex::GamepadActions moving;
        gex::InputFrame directional{};
        moving.merge(gex::GamepadState{0, axes[direction][0], axes[direction][1], 0, 0, GEX_CONTROLLER_WII_NUNCHUK},
                     true, directional);
        ok &=
            directional.primary == gex::action(actions[direction]) && directional.direction != gex::MenuDirection::None;
        gex::GamepadActions capture;
        gex_input_capture_controller(GEX_CONTROLLER_WII_NUNCHUK);
        gex::InputFrame frame{};
        capture.merge(gex::GamepadState{0, axes[direction][0], axes[direction][1], 0, 0, GEX_CONTROLLER_WII_NUNCHUK},
                      true, frame);
        uint32_t code = 0;
        ok &= gex_input_capture_poll(&code) && code == stick_bits[direction];
        gex_input_capture_cancel();
        capture.merge(gex::GamepadState{}, true, frame);
        gex_input_capture_controller(GEX_CONTROLLER_WII_NUNCHUK);
        capture.merge(gex::GamepadState{buttons[direction], 0, 0, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, frame);
        ok &= gex_input_capture_poll(&code) && code == buttons[direction];
        gex_input_capture_cancel();
    }
    ok &= gex_input_bindings_apply(nunchuk, GEX_INPUT_DEVICE_CONTROLLER, GEX_BIND_JUMP, 1, GEX_PAD_STICK_UP,
                                   GEX_OVERLAP_REPLACE) == 1;
    gex::GamepadActions remapped;
    gex::InputFrame stick_jump{};
    remapped.merge(gex::GamepadState{0, 0, -25000, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, stick_jump);
    ok &= stick_jump.primary == gex::action(gex::Action::Jump);
    gex::InputFrame dpad_up{};
    remapped.merge(gex::GamepadState{GEX_PAD_UP, 0, 0, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, dpad_up);
    ok &= dpad_up.primary == gex::action(gex::Action::Up) && dpad_up.direction == gex::MenuDirection::Up;
    gex_input_bindings_set_controller_preset(nunchuk, GEX_CONTROLLER_WII_NUNCHUK, GEX_PAD_PRESET_DEFAULT);
    (void)gex_input_consume_ui_clear();
    (void)gex_input_consume_ui_tab();
    for (int profile = 1; profile < GEX_CONTROLLER_PROFILE_COUNT; ++profile) {
        auto *bindings = gex_settings_controller_bindings_mut(profile);
        gex_input_bindings_set_defaults(bindings);
        gex_input_bindings_set_controller_preset(bindings, profile, GEX_PAD_PRESET_DEFAULT);
        bindings->pad[GEX_BIND_JUMP][0] = GEX_PAD_WEST << (profile - 1);
        bindings->pad_deadzone = 30 + profile * 15;
        bindings->pad_trigger_threshold = 10 + profile * 20;
    }
    for (int profile = 1; profile < GEX_CONTROLLER_PROFILE_COUNT; ++profile) {
        gex::GamepadActions pad;
        for (int button = 1; button < GEX_CONTROLLER_PROFILE_COUNT; ++button) {
            gex::InputFrame frame{};
            pad.merge(gex::GamepadState{static_cast<unsigned>(GEX_PAD_WEST) << (button - 1), 0, 0, 0, 0, profile}, true,
                      frame);
            ok &= bool(frame.primary & gex::action(gex::Action::Jump)) == (button == profile);
        }
        gex::InputFrame frame{};
        pad.merge(gex::GamepadState{0, 20000, 0, 0, 20000, profile}, true, frame);
        ok &= bool(frame.primary & gex::action(gex::Action::Right)) == (profile < 3);
        ok &= bool(frame.primary & gex::action(gex::Action::Run)) == (profile < 3);
    }
    gex::GamepadActions pad;
    gex_input_capture_controller(GEX_CONTROLLER_WII_NUNCHUK);
    gex::InputFrame frame{};
    pad.merge(gex::GamepadState{GEX_PAD_WEST, 0, 0, 0, 0, GEX_CONTROLLER_GAMECUBE}, true, frame);
    uint32_t code = 0;
    ok &= !gex_input_capture_poll(&code) && !frame.primary && !frame.character;
    pad.merge(gex::GamepadState{0, 0, 0, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, frame);
    pad.merge(gex::GamepadState{GEX_PAD_WEST, 0, 0, 0, 0, GEX_CONTROLLER_WII_NUNCHUK}, true, frame);
    ok &= gex_input_capture_poll(&code) && code == GEX_PAD_WEST;
    gex_input_capture_cancel();
    gex_input_set_controller_profile(GEX_CONTROLLER_SHARED);
    *settings = saved;
    if (!ok)
        std::fputs("controller profile isolation or capture filtering failed\n", stderr);
    return ok;
}

} // namespace

int main(int argc, char **argv) {
    if (argc == 1)
        return test_menu_bindings() && test_actions() && test_input() && test_unavailable_intro_video() &&
                       test_gamepad_disconnect_pause() && test_input_remapping() && test_controller_profiles()
                   ? 0
                   : 1;
    if (argc == 2 && std::strcmp(argv[1], "--window") == 0)
        return test_window() ? 0 : 1;
    if (argc == 2 && std::strcmp(argv[1], "--posted-close") == 0)
        return test_posted_close() ? 0 : 1;
#ifdef GEX_TEST_SDL_GAMEPAD
    if (argc == 2 && std::strcmp(argv[1], "--gamepad") == 0)
        return test_gamepad();
#endif
    std::fputs("usage: gex_input_test [--window | --posted-close]\n", stderr);
    return 2;
}
