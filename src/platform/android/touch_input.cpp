#include "touch_input.h"

#include "../sdl2/touch_overlay.h"
#include "gex/game/settings.h"

#include <SDL.h>
#include <jni.h>

#include <atomic>
#include <cstdint>

namespace {

std::atomic<std::uint32_t> g_back_count{0};
std::uint32_t g_seen_back_count = 0;

} // namespace

namespace gex::android {

extern "C" void gex_android_apply_avoid_notch(int enabled);

void init_input() {
    const GexSettings *settings = gex_settings_get();
    if (settings) {
        gex_android_apply_avoid_notch(settings->avoid_notch);
        gex_settings_apply_controls();
    }
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID mid = env->GetMethodID(clazz, "pushDeviceCapabilities", "()V");
        if (mid) {
            env->CallVoidMethod(activity, mid);
        }
        if (env->ExceptionCheck())
            env->ExceptionClear();
        env->DeleteLocalRef(clazz);
    }
    env->DeleteLocalRef(activity);
}

bool consume_back_trigger() {
    const std::uint32_t now = g_back_count.load(std::memory_order_acquire);
    if (now != g_seen_back_count) {
        g_seen_back_count = now;
        return true;
    }
    return false;
}

void set_refresh_rate(int frames_per_second) {
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID method = env->GetMethodID(clazz, "applyFrameRate", "(I)V");
        if (method)
            env->CallVoidMethod(activity, method, frames_per_second);
        if (env->ExceptionCheck())
            env->ExceptionClear();
        env->DeleteLocalRef(clazz);
    }
    env->DeleteLocalRef(activity);
}

void vibrate(bool press) {
    JNIEnv *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env)
        return;
    jobject activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (!activity)
        return;
    jclass clazz = env->GetObjectClass(activity);
    if (clazz) {
        jmethodID mid = env->GetMethodID(clazz, "vibrateTouch", "(Z)V");
        if (mid) {
            env->CallVoidMethod(activity, mid, press ? JNI_TRUE : JNI_FALSE);
        }
        if (env->ExceptionCheck())
            env->ExceptionClear();
        env->DeleteLocalRef(clazz);
    }
    env->DeleteLocalRef(activity);
}

} // namespace gex::android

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

extern "C" JNIEXPORT void JNICALL Java_com_gex_port_GexActivity_nativeSetSafeAreaInsets(JNIEnv *, jobject, jint left,
                                                                                        jint top, jint right,
                                                                                        jint bottom) {
    gex::sdl::touch_overlay().set_safe_area(static_cast<int>(left), static_cast<int>(top), static_cast<int>(right),
                                            static_cast<int>(bottom));
}

extern "C" JNIEXPORT void JNICALL Java_com_gex_port_GexActivity_nativeSetDeviceCapabilities(
    JNIEnv *, jobject, jboolean hasTouchscreen, jboolean hasHardwareKeyboard) {
    gex::sdl::touch_overlay().set_android_device_caps(hasTouchscreen != JNI_FALSE, hasHardwareKeyboard != JNI_FALSE);
}

extern "C" JNIEXPORT void JNICALL Java_com_gex_port_GexActivity_nativeTriggerBack(JNIEnv *, jobject) {
    if (gex::sdl::touch_overlay().editing()) {
        gex::sdl::touch_overlay().close_editor(false);
        return;
    }
    g_back_count.fetch_add(1u, std::memory_order_release);
}
