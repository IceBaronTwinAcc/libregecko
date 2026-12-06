#include "touch_input.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "gex/game/globals.h"
#include "gex/engine/render_api.h"
#include "gex/game/settings.h"

#include <SDL.h>
#include <android/log.h>
#include <jni.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

// Touch control IDs shared with Kotlin GexActivity.
constexpr int kBtnJump = 1;
constexpr int kBtnWhip = 2;
constexpr int kBtnLash = 3;
constexpr int kBtnRun = 4;
constexpr int kBtnPause = 5;

constexpr float kAxisThreshold = 0.35f;

std::atomic<std::uint32_t> g_touch_button_mask{0};
std::atomic<std::uint32_t> g_touch_dir_mask{0};
std::atomic<std::uint32_t> g_touch_pause_count{0};
std::atomic<std::uint32_t> g_touch_back_count{0};

std::uint32_t g_prev_touch_buttons = 0;
std::uint32_t g_prev_touch_dirs = 0;
std::uint32_t g_seen_pause_count = 0;
std::uint32_t g_seen_back_count = 0;

SDL_GameController *g_controller = nullptr;
std::uint32_t g_prev_pad_buttons = 0;
std::uint32_t g_prev_pad_dirs = 0;

void handle_pause_trigger(gex::InputFrame &frame) {
    const bool in_gameplay_level = gGameLevelFlowState == 1 && !gDemoShowing && !gLevelM1EnterLevelStateFlag &&
                                   (gCurrentLevelIndex < 63 || gCurrentLevelIndex > 69);
    if (gGraphicsRedrawRequested != 0 && gMusicPlaybackPaused != 0) {
        gGraphicsRedrawRequested = 0;
        gMusicPlaybackPaused = 0;
    } else if (in_gameplay_level && gGraphicsRedrawRequested == 0) {
        gGraphicsRedrawRequested = 1;
        gMusicPlaybackPaused = 1;
    } else {
        frame.character = 0x1b;
    }
}

void notify_physical_controller_connected(bool connected) {
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID mid = env->GetMethodID(clazz, "onPhysicalControllerChanged", "(Z)V");
        if (mid) {
            env->CallVoidMethod(activity, mid, connected ? JNI_TRUE : JNI_FALSE);
        }
        if (env->ExceptionCheck())
            env->ExceptionClear();
        env->DeleteLocalRef(clazz);
    }
    env->DeleteLocalRef(activity);
}

void open_first_controller() {
    if (g_controller && SDL_GameControllerGetAttached(g_controller)) {
        notify_physical_controller_connected(true);
        return;
    }
    if (g_controller) {
        SDL_GameControllerClose(g_controller);
        g_controller = nullptr;
    }
    bool found_physical_joystick = false;
    const int num = SDL_NumJoysticks();
    for (int i = 0; i < num; ++i) {
        if (SDL_IsGameController(i)) {
            g_controller = SDL_GameControllerOpen(i);
            if (g_controller) {
                notify_physical_controller_connected(true);
                return;
            }
        }
#if SDL_VERSION_ATLEAST(2, 0, 14)
        if (SDL_JoystickIsVirtual(i))
            continue;
#endif
        const char *name = SDL_JoystickNameForIndex(i);
        if (name && std::strstr(name, "Accelerometer") != nullptr)
            continue;
        found_physical_joystick = true;
    }
    notify_physical_controller_connected(found_physical_joystick);
}

} // namespace

extern "C" void gex_android_apply_avoid_notch(int enabled);

namespace gex::android {

void init_input() {
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);
    open_first_controller();
    const GexSettings *settings = gex_settings_get();
    if (settings) {
        gex_android_apply_avoid_notch(settings->avoid_notch);
        gex_settings_apply_controls();
    }
}

void shutdown_input() {
    if (g_controller) {
        SDL_GameControllerClose(g_controller);
        g_controller = nullptr;
    }
}

void handle_controller_event(const SDL_Event &event) {
    if (event.type == SDL_CONTROLLERDEVICEADDED || event.type == SDL_CONTROLLERDEVICEREMOVED ||
        event.type == SDL_JOYDEVICEADDED || event.type == SDL_JOYDEVICEREMOVED) {
        open_first_controller();
    }
}

bool is_skip_pressed() {
    if (g_touch_button_mask.load(std::memory_order_acquire) != 0)
        return true;
    const std::uint32_t pause_now = g_touch_pause_count.load(std::memory_order_acquire);
    if (pause_now != g_seen_pause_count) {
        g_seen_pause_count = pause_now;
        return true;
    }
    const std::uint32_t back_now = g_touch_back_count.load(std::memory_order_acquire);
    if (back_now != g_seen_back_count) {
        g_seen_back_count = back_now;
        return true;
    }
    if (g_controller && SDL_GameControllerGetAttached(g_controller)) {
        static constexpr SDL_GameControllerButton skip_btns[] = {
            SDL_CONTROLLER_BUTTON_A,
            SDL_CONTROLLER_BUTTON_B,
            SDL_CONTROLLER_BUTTON_X,
            SDL_CONTROLLER_BUTTON_Y,
            SDL_CONTROLLER_BUTTON_START,
            SDL_CONTROLLER_BUTTON_BACK,
        };
        for (SDL_GameControllerButton btn : skip_btns) {
            if (SDL_GameControllerGetButton(g_controller, btn) != 0)
                return true;
        }
    }
    return false;
}

void merge_input(bool sample_primary, InputFrame &frame) {
    // 1. Touch controls from RadialGamePad.
    const std::uint32_t t_btn = g_touch_button_mask.load(std::memory_order_acquire);
    const std::uint32_t t_dir = g_touch_dir_mask.load(std::memory_order_acquire);
    const std::uint32_t t_btn_pressed = t_btn & ~g_prev_touch_buttons;
    const std::uint32_t t_dir_pressed = t_dir & ~g_prev_touch_dirs;
    g_prev_touch_buttons = t_btn;
    g_prev_touch_dirs = t_dir;

    std::uint32_t bits = 0;
    if (t_dir & (1u << 0))
        bits |= action(Action::Up);
    if (t_dir & (1u << 1))
        bits |= action(Action::Down);
    if (t_dir & (1u << 2))
        bits |= action(Action::Left);
    if (t_dir & (1u << 3))
        bits |= action(Action::Right);

    if (t_btn & (1u << kBtnJump))
        bits |= action(Action::Jump);
    if (t_btn & (1u << kBtnWhip))
        bits |= action(Action::Whip);
    if (t_btn & (1u << kBtnLash))
        bits |= action(Action::Lash);
    if (t_btn & (1u << kBtnRun))
        bits |= action(Action::Run);

    // 2. Physical SDL_GameController (Bluetooth / USB / Android TV / handheld).
    std::uint32_t p_btn = 0;
    std::uint32_t p_dir = 0;
    if (g_controller && SDL_GameControllerGetAttached(g_controller)) {
        const Sint16 lx = SDL_GameControllerGetAxis(g_controller, SDL_CONTROLLER_AXIS_LEFTX);
        const Sint16 ly = SDL_GameControllerGetAxis(g_controller, SDL_CONTROLLER_AXIS_LEFTY);
        constexpr Sint16 kDeadzone = 10000;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_UP) || ly < -kDeadzone)
            p_dir |= 1u << 0;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ly > kDeadzone)
            p_dir |= 1u << 1;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || lx < -kDeadzone)
            p_dir |= 1u << 2;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || lx > kDeadzone)
            p_dir |= 1u << 3;

        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_A))
            p_btn |= 1u << kBtnJump;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_X))
            p_btn |= 1u << kBtnWhip;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_B))
            p_btn |= 1u << kBtnLash;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_Y) ||
            SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) ||
            SDL_GameControllerGetAxis(g_controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000)
            p_btn |= 1u << kBtnRun;
        if (SDL_GameControllerGetButton(g_controller, SDL_CONTROLLER_BUTTON_START))
            p_btn |= 1u << kBtnPause;
    }

    const std::uint32_t p_btn_pressed = p_btn & ~g_prev_pad_buttons;
    const std::uint32_t p_dir_pressed = p_dir & ~g_prev_pad_dirs;
    g_prev_pad_buttons = p_btn;
    g_prev_pad_dirs = p_dir;

    if (p_dir & (1u << 0))
        bits |= action(Action::Up);
    if (p_dir & (1u << 1))
        bits |= action(Action::Down);
    if (p_dir & (1u << 2))
        bits |= action(Action::Left);
    if (p_dir & (1u << 3))
        bits |= action(Action::Right);
    if (p_btn & (1u << kBtnJump))
        bits |= action(Action::Jump);
    if (p_btn & (1u << kBtnWhip))
        bits |= action(Action::Whip);
    if (p_btn & (1u << kBtnLash))
        bits |= action(Action::Lash);
    if (p_btn & (1u << kBtnRun))
        bits |= action(Action::Run);

    if (sample_primary)
        frame.primary |= bits;

    // Menu navigation directions (edge-triggered).
    const std::uint32_t dir_pressed = t_dir_pressed | p_dir_pressed;
    if (frame.direction == MenuDirection::None) {
        if (dir_pressed & (1u << 0))
            frame.direction = MenuDirection::Up;
        else if (dir_pressed & (1u << 1))
            frame.direction = MenuDirection::Down;
        else if (dir_pressed & (1u << 2))
            frame.direction = MenuDirection::Left;
        else if (dir_pressed & (1u << 3))
            frame.direction = MenuDirection::Right;
    }

    // Pause / Back / Confirm edge triggers.
    const std::uint32_t pause_now = g_touch_pause_count.load(std::memory_order_acquire);
    const bool pause_triggered = (pause_now != g_seen_pause_count) || ((p_btn_pressed & (1u << kBtnPause)) != 0);
    g_seen_pause_count = pause_now;

    const std::uint32_t back_now = g_touch_back_count.load(std::memory_order_acquire);
    const bool back_triggered = (back_now != g_seen_back_count);
    g_seen_back_count = back_now;

    if (pause_triggered) {
        handle_pause_trigger(frame);
    } else if (back_triggered) {
        frame.character = 0x1b;
    } else if (((t_btn_pressed | p_btn_pressed) & (1u << kBtnJump)) != 0 && frame.character == 0) {
        frame.character = '\r';
    }
}

} // namespace gex::android

extern "C" void gex_android_apply_touch_settings(int dpad_style, int opacity, int scale, int haptics) {
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID mid = env->GetMethodID(clazz, "applyTouchSettings", "(IIII)V");
        if (mid) {
            env->CallVoidMethod(activity, mid, static_cast<jint>(dpad_style), static_cast<jint>(opacity),
                                static_cast<jint>(scale), static_cast<jint>(haptics));
        }
        if (env->ExceptionCheck())
            env->ExceptionClear();
        env->DeleteLocalRef(clazz);
    }
    env->DeleteLocalRef(activity);
}

extern "C" void gex_android_apply_avoid_notch(int enabled) {
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID mid = env->GetMethodID(clazz, "applyAvoidNotch", "(Z)V");
        if (mid) {
            env->CallVoidMethod(activity, mid, enabled ? JNI_TRUE : JNI_FALSE);
        }
        if (env->ExceptionCheck())
            env->ExceptionClear();
        env->DeleteLocalRef(clazz);
    }
    env->DeleteLocalRef(activity);
}

extern "C" JNIEXPORT void JNICALL Java_com_gex_port_GexActivity_nativeSetTouchButton(JNIEnv *, jobject, jint buttonId,
                                                                                     jboolean pressed) {
    if (buttonId == kBtnPause) {
        if (pressed)
            g_touch_pause_count.fetch_add(1u, std::memory_order_release);
        return;
    }
    if (buttonId < 0 || buttonId >= 31)
        return;
    const std::uint32_t bit = 1u << static_cast<unsigned>(buttonId);
    if (pressed)
        g_touch_button_mask.fetch_or(bit, std::memory_order_release);
    else
        g_touch_button_mask.fetch_and(~bit, std::memory_order_release);
}

extern "C" JNIEXPORT void JNICALL Java_com_gex_port_GexActivity_nativeSetTouchDirection(JNIEnv *, jobject, jfloat xAxis,
                                                                                        jfloat yAxis) {
    std::uint32_t mask = 0;
    if (yAxis < -kAxisThreshold)
        mask |= 1u << 0; // Up
    if (yAxis > kAxisThreshold)
        mask |= 1u << 1; // Down
    if (xAxis < -kAxisThreshold)
        mask |= 1u << 2; // Left
    if (xAxis > kAxisThreshold)
        mask |= 1u << 3; // Right
    g_touch_dir_mask.store(mask, std::memory_order_release);
}

extern "C" JNIEXPORT void JNICALL Java_com_gex_port_GexActivity_nativeTriggerBack(JNIEnv *, jobject) {
    g_touch_back_count.fetch_add(1u, std::memory_order_release);
}
