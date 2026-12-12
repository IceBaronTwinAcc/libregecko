#include "touch_input.h"

#include "../gamepad.h"
#include "gex/game/settings.h"

#include <SDL.h>
#include <android/log.h>
#include <jni.h>

#include <atomic>
#include <cmath>
#include <cstdint>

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

} // namespace

namespace gex::android {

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

extern "C" void gex_android_apply_avoid_notch(int enabled);

void init_input() {
    const GexSettings *settings = gex_settings_get();
    if (settings) {
        gex_android_apply_avoid_notch(settings->avoid_notch);
        gex_settings_apply_controls();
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
    return false;
}

void merge_input(bool sample_primary, InputFrame &frame) {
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

    if (sample_primary)
        frame.primary |= bits;

    // Menu navigation directions (edge-triggered).
    if (frame.direction == MenuDirection::None) {
        if (t_dir_pressed & (1u << 0))
            frame.direction = MenuDirection::Up;
        else if (t_dir_pressed & (1u << 1))
            frame.direction = MenuDirection::Down;
        else if (t_dir_pressed & (1u << 2))
            frame.direction = MenuDirection::Left;
        else if (t_dir_pressed & (1u << 3))
            frame.direction = MenuDirection::Right;
    }

    // Pause / Back / Confirm edge triggers.
    const std::uint32_t pause_now = g_touch_pause_count.load(std::memory_order_acquire);
    const bool pause_triggered = pause_now != g_seen_pause_count;
    g_seen_pause_count = pause_now;

    const std::uint32_t back_now = g_touch_back_count.load(std::memory_order_acquire);
    const bool back_triggered = (back_now != g_seen_back_count);
    g_seen_back_count = back_now;

    if (pause_triggered) {
        apply_pause_input(frame);
    } else if (back_triggered) {
        frame.character = 0x1b;
    } else if ((t_btn_pressed & (1u << kBtnJump)) != 0 && frame.character == 0) {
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

extern "C" void gex_android_open_touch_editor() {
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID mid = env->GetMethodID(clazz, "openTouchEditor", "()V");
        if (mid) {
            env->CallVoidMethod(activity, mid);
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
