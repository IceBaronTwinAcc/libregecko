#include "touch_overlay.h"
#include "circle_geometry.h"

#include "touch_icons_data.h"
#include "../gamepad.h"
#include "gex/game/settings.h"

#ifdef __ANDROID__
#include "../android/touch_input.h"
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <utility>
#if defined(_WIN32) && !defined(GEX_UWP)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace gex::sdl {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kMinItemScale = 0.50f;
constexpr float kMaxItemScale = 2.00f;
constexpr float kStickDeadzone = 0.22f;
constexpr float kAxisThreshold = 0.35f;

constexpr std::uint32_t kBtnBitJump = 1u << 1;
constexpr std::uint32_t kBtnBitWhip = 1u << 2;
constexpr std::uint32_t kBtnBitLash = 1u << 3;
constexpr std::uint32_t kBtnBitRun = 1u << 4;
constexpr std::uint32_t kBtnBitPause = 1u << 5;

enum ToolbarAction : int {
    kActAdd = 1,
    kActRemove = 2,
    kActScaleDown = 3,
    kActScaleUp = 4,
    kActReset = 5,
    kActCancel = 6,
    kActSave = 7,
    kActScaleReadout = 8,
    kActPickBase = 100, // + static_cast<int>(TouchControlType)
    kActPickCancel = 199,
};

bool is_directional(TouchControlType t) {
    return t == TouchControlType::DPad || t == TouchControlType::Stick;
}

std::uint32_t button_bit(TouchControlType t) {
    switch (t) {
    case TouchControlType::Jump:
        return kBtnBitJump;
    case TouchControlType::Whip:
        return kBtnBitWhip;
    case TouchControlType::Lash:
        return kBtnBitLash;
    case TouchControlType::Run:
        return kBtnBitRun;
    case TouchControlType::Pause:
        return kBtnBitPause;
    default:
        return 0;
    }
}

float base_diameter_units(TouchControlType t) {
    switch (t) {
    case TouchControlType::DPad:
    case TouchControlType::Stick:
        return 144.0f;
    case TouchControlType::Pause:
        return 46.0f;
    default:
        return 64.0f;
    }
}

const char *type_token(TouchControlType t) {
    switch (t) {
    case TouchControlType::DPad:
        return "dpad";
    case TouchControlType::Stick:
        return "stick";
    case TouchControlType::Jump:
        return "jump";
    case TouchControlType::Whip:
        return "whip";
    case TouchControlType::Lash:
        return "lash";
    case TouchControlType::Run:
        return "run";
    case TouchControlType::Pause:
        return "pause";
    }
    return "jump";
}

bool parse_type_token(const std::string &tok, TouchControlType &out) {
    if (tok == "dpad") {
        out = TouchControlType::DPad;
        return true;
    }
    if (tok == "stick") {
        out = TouchControlType::Stick;
        return true;
    }
    if (tok == "jump") {
        out = TouchControlType::Jump;
        return true;
    }
    if (tok == "whip") {
        out = TouchControlType::Whip;
        return true;
    }
    if (tok == "lash") {
        out = TouchControlType::Lash;
        return true;
    }
    if (tok == "run") {
        out = TouchControlType::Run;
        return true;
    }
    if (tok == "pause") {
        out = TouchControlType::Pause;
        return true;
    }
    return false;
}

const char *control_label(TouchControlType t) {
    switch (t) {
    case TouchControlType::DPad:
        return "DPAD";
    case TouchControlType::Stick:
        return "STICK";
    case TouchControlType::Jump:
        return "JUMP";
    case TouchControlType::Whip:
        return "WHIP";
    case TouchControlType::Lash:
        return "LASH";
    case TouchControlType::Run:
        return "RUN";
    case TouchControlType::Pause:
        return "PAUSE";
    }
    return "";
}

bool point_in_rect(float px, float py, const SDL_FRect &r) {
    return px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h;
}

// Compact 5x7 uppercase/digit/symbol bitmap font for crisp SDL overlay labels.
void glyph_rows(char c, std::uint8_t rows[7]) {
    if (c >= 'a' && c <= 'z')
        c = static_cast<char>(c - 'a' + 'A');
    static constexpr std::uint8_t kBlank[7] = {0, 0, 0, 0, 0, 0, 0};
    auto set = [&](std::uint8_t r0, std::uint8_t r1, std::uint8_t r2, std::uint8_t r3, std::uint8_t r4,
                   std::uint8_t r5, std::uint8_t r6) {
        rows[0] = r0;
        rows[1] = r1;
        rows[2] = r2;
        rows[3] = r3;
        rows[4] = r4;
        rows[5] = r5;
        rows[6] = r6;
    };
    switch (c) {
    case 'A': set(0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11); return;
    case 'B': set(0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e); return;
    case 'C': set(0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e); return;
    case 'D': set(0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e); return;
    case 'E': set(0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f); return;
    case 'F': set(0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10); return;
    case 'G': set(0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0e); return;
    case 'H': set(0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11); return;
    case 'I': set(0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e); return;
    case 'J': set(0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0c); return;
    case 'K': set(0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11); return;
    case 'L': set(0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f); return;
    case 'M': set(0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11); return;
    case 'N': set(0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11); return;
    case 'O': set(0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e); return;
    case 'P': set(0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10); return;
    case 'Q': set(0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d); return;
    case 'R': set(0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11); return;
    case 'S': set(0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e); return;
    case 'T': set(0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04); return;
    case 'U': set(0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e); return;
    case 'V': set(0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04); return;
    case 'W': set(0x11, 0x11, 0x11, 0x15, 0x15, 0x1b, 0x11); return;
    case 'X': set(0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11); return;
    case 'Y': set(0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04); return;
    case 'Z': set(0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f); return;
    case '0': set(0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e); return;
    case '1': set(0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e); return;
    case '2': set(0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f); return;
    case '3': set(0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e); return;
    case '4': set(0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02); return;
    case '5': set(0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e); return;
    case '6': set(0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e); return;
    case '7': set(0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08); return;
    case '8': set(0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e); return;
    case '9': set(0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c); return;
    case '+': set(0x00, 0x04, 0x04, 0x1f, 0x04, 0x04, 0x00); return;
    case '-': set(0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00); return;
    case '%': set(0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03); return;
    default: std::memcpy(rows, kBlank, 7); return;
    }
}

void draw_filled_circle(SDL_Renderer *r, float cx, float cy, float radius, SDL_Color col, int segments = 32) {
    if (radius <= 0.5f || col.a == 0)
        return;
    const auto &geometry = circle_geometry(segments);
    segments = geometry.segments;
    std::array<SDL_Vertex, 37> verts{};
    verts[0].position = {cx, cy};
    verts[0].color = col;
    for (int i = 0; i < segments; ++i) {
        verts[static_cast<size_t>(i + 1)].position = {cx + geometry.points[i].x * radius,
                                                      cy + geometry.points[i].y * radius};
        verts[static_cast<size_t>(i + 1)].color = col;
    }
    SDL_RenderGeometry(r, nullptr, verts.data(), segments + 1, geometry.filled_indices.data(), segments * 3);
}

void draw_ring(SDL_Renderer *r, float cx, float cy, float inner_r, float outer_r, SDL_Color col, int segments = 32) {
    if (outer_r <= inner_r || col.a == 0)
        return;
    const auto &geometry = circle_geometry(segments);
    segments = geometry.segments;
    std::array<SDL_Vertex, 72> verts{};
    for (int i = 0; i < segments; ++i) {
        const float ca = geometry.points[i].x;
        const float sa = geometry.points[i].y;
        verts[static_cast<size_t>(i * 2 + 0)].position = {cx + ca * inner_r, cy + sa * inner_r};
        verts[static_cast<size_t>(i * 2 + 0)].color = col;
        verts[static_cast<size_t>(i * 2 + 1)].position = {cx + ca * outer_r, cy + sa * outer_r};
        verts[static_cast<size_t>(i * 2 + 1)].color = col;

    }
    SDL_RenderGeometry(r, nullptr, verts.data(), segments * 2, geometry.ring_indices.data(), segments * 6);
}

void draw_triangle(SDL_Renderer *r, float x0, float y0, float x1, float y1, float x2, float y2, SDL_Color col) {
    SDL_Vertex v[3]{};
    v[0].position = {x0, y0};
    v[0].color = col;
    v[1].position = {x1, y1};
    v[1].color = col;
    v[2].position = {x2, y2};
    v[2].color = col;
    SDL_RenderGeometry(r, nullptr, v, 3, nullptr, 0);
}

void draw_filled_rect(SDL_Renderer *r, const SDL_FRect &rect, SDL_Color col) {
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    SDL_RenderFillRectF(r, &rect);
}

void draw_outline_rect(SDL_Renderer *r, const SDL_FRect &rect, float thickness, SDL_Color col) {
    draw_filled_rect(r, {rect.x, rect.y, rect.w, thickness}, col);
    draw_filled_rect(r, {rect.x, rect.y + rect.h - thickness, rect.w, thickness}, col);
    draw_filled_rect(r, {rect.x, rect.y + thickness, thickness, std::max(0.0f, rect.h - 2.0f * thickness)}, col);
    draw_filled_rect(
        r, {rect.x + rect.w - thickness, rect.y + thickness, thickness, std::max(0.0f, rect.h - 2.0f * thickness)},
        col);
}

void draw_text_centered(SDL_Renderer *r, const char *text, float cx, float cy, float pixel_size, SDL_Color col) {
    if (!text || text[0] == '\0' || pixel_size <= 0.0f || col.a == 0)
        return;
    const int len = static_cast<int>(std::strlen(text));
    const float total_w = static_cast<float>(len * 6 - 1) * pixel_size;
    const float total_h = 7.0f * pixel_size;
    const float start_x = cx - total_w * 0.5f;
    const float start_y = cy - total_h * 0.5f;
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
    for (int i = 0; i < len; ++i) {
        std::uint8_t rows[7];
        glyph_rows(text[i], rows);
        const float gx = start_x + static_cast<float>(i * 6) * pixel_size;
        for (int row = 0; row < 7; ++row) {
            const std::uint8_t bits = rows[row];
            if (!bits)
                continue;
            for (int col_i = 0; col_i < 5; ++col_i) {
                if (bits & (1u << (4 - col_i))) {
                    const SDL_FRect px{gx + static_cast<float>(col_i) * pixel_size,
                                       start_y + static_cast<float>(row) * pixel_size, pixel_size, pixel_size};
                    SDL_RenderFillRectF(r, &px);
                }
            }
        }
    }
}

SDL_Color scale_alpha(SDL_Color c, float alpha_factor) {
    const int a = static_cast<int>(std::lround(static_cast<float>(c.a) * std::clamp(alpha_factor, 0.0f, 1.0f)));
    c.a = static_cast<Uint8>(std::clamp(a, 0, 255));
    return c;
}

template <typename T> void append_render_value(std::vector<std::uint32_t> &key, T value) {
    std::uint32_t bits = 0;
    static_assert(sizeof(value) <= sizeof(bits));
    std::memcpy(&bits, &value, sizeof(value));
    key.push_back(bits);
}

void append_item_layout(std::vector<std::uint32_t> &key, const TouchControlItem &item) {
    append_render_value(key, item.id);
    append_render_value(key, item.type);
    append_render_value(key, item.x);
    append_render_value(key, item.y);
    append_render_value(key, item.scale);
}

void expand_control_regions(std::vector<SDL_Rect> &regions, const std::vector<SDL_Rect> &bounds) {
    regions.erase(std::remove_if(regions.begin(), regions.end(), [](const SDL_Rect &r) { return !r.w || !r.h; }),
                  regions.end());
    // Keep overlapping controls whole so clipping cannot alter icon sampling or blend order.
    for (auto &region : regions) {
        bool expanded;
        do {
            expanded = false;
            for (const auto &control : bounds) {
                if (!SDL_HasIntersection(&region, &control))
                    continue;
                SDL_Rect combined;
                SDL_UnionRect(&region, &control, &combined);
                if (SDL_RectEquals(&combined, &region) != SDL_TRUE) {
                    region = combined;
                    expanded = true;
                }
            }
        } while (expanded);
    }
    for (std::size_t i = 0; i < regions.size(); ++i)
        for (std::size_t j = i + 1; j < regions.size();) {
            if (SDL_RectEquals(&regions[i], &regions[j]))
                regions.erase(regions.begin() + j);
            else
                ++j;
        }
}

} // namespace

TouchOverlay &touch_overlay() {
    static TouchOverlay instance;
    return instance;
}

void TouchOverlay::init() {
    if (initialized_)
        return;
    initialized_ = true;
    const GexSettings *s = gex_settings_get();
    if (s) {
        dpad_style_ = GEX_TOUCH_PAD_DPAD;
        opacity_ = std::clamp(s->touch_opacity, 10, 100);
        global_scale_ = 100;
        haptics_ = s->touch_haptics;
    }
    load_layout();
    settings_initialized_ = true;
    refresh_device_state();
}

namespace {

bool detect_direct_touchscreen(bool android_caps_known, bool android_has_touchscreen) {
#if defined(__ANDROID__)
    if (android_caps_known && android_has_touchscreen)
        return true;
#else
    (void)android_caps_known;
    (void)android_has_touchscreen;
#endif
#if defined(__EMSCRIPTEN__)
    if (emscripten_run_script_int("('ontouchstart' in window || navigator.maxTouchPoints > 0) ? 1 : 0") != 0)
        return true;
#endif
    const int count = SDL_GetNumTouchDevices();
    for (int i = 0; i < count; ++i) {
        const SDL_TouchID tid = SDL_GetTouchDevice(i);
        if (tid != 0 && SDL_GetTouchDeviceType(tid) == SDL_TOUCH_DEVICE_DIRECT)
            return true;
    }
    return false;
}

bool detect_physical_keyboard(bool android_caps_known, bool android_has_keyboard) {
#if defined(__ANDROID__)
    return android_caps_known && android_has_keyboard;
#elif defined(__linux__)
    (void)android_caps_known;
    (void)android_has_keyboard;
    std::ifstream in("/proc/bus/input/devices");
    if (!in)
        return true;
    std::string line;
    bool has_ev_key = false;
    while (std::getline(in, line)) {
        if (line.empty()) {
            has_ev_key = false;
            continue;
        }
        if (line.rfind("B: EV=", 0) == 0) {
            const unsigned long ev = std::strtoul(line.c_str() + 6, nullptr, 16);
            has_ev_key = (ev & (1UL << 1)) != 0; // EV_KEY
        } else if (has_ev_key && line.rfind("B: KEY=", 0) == 0) {
            const std::size_t last_space = line.find_last_of(' ');
            const char *last_word = (last_space != std::string::npos && last_space >= 7)
                                        ? (line.c_str() + last_space + 1)
                                        : (line.c_str() + 7);
            const unsigned long long low = std::strtoull(last_word, nullptr, 16);
            // Bits 16..25 correspond to KEY_Q..KEY_P in linux/input-event-codes.h.
            if ((low & 0x03FF0000ULL) == 0x03FF0000ULL)
                return true;
        }
    }
    return false;
#elif defined(_WIN32) && !defined(GEX_UWP)
    (void)android_caps_known;
    (void)android_has_keyboard;
    UINT num_devices = 0;
    if (GetRawInputDeviceList(nullptr, &num_devices, sizeof(RAWINPUTDEVICELIST)) != 0 || num_devices == 0)
        return false;
    std::vector<RAWINPUTDEVICELIST> list(num_devices);
    if (GetRawInputDeviceList(list.data(), &num_devices, sizeof(RAWINPUTDEVICELIST)) == static_cast<UINT>(-1))
        return true;
    for (UINT i = 0; i < num_devices; ++i) {
        if (list[i].dwType != RIM_TYPEKEYBOARD)
            continue;
        RID_DEVICE_INFO info{};
        info.cbSize = sizeof(info);
        UINT size = sizeof(info);
        if (GetRawInputDeviceInfoA(list[i].hDevice, RIDI_DEVICEINFO, &info, &size) != static_cast<UINT>(-1)) {
            if (info.keyboard.dwNumberOfKeysTotal >= 60)
                return true;
        } else {
            return true;
        }
    }
    return false;
#elif defined(__EMSCRIPTEN__)
    (void)android_caps_known;
    (void)android_has_keyboard;
    const int touch_only = emscripten_run_script_int(
        "(window.matchMedia && window.matchMedia('(pointer: coarse)').matches && "
        "!window.matchMedia('(any-pointer: fine)').matches) ? 1 : 0");
    return touch_only == 0;
#else
    (void)android_caps_known;
    (void)android_has_keyboard;
    return true;
#endif
}

} // namespace

void TouchOverlay::set_android_device_caps(bool has_touchscreen, bool has_hardware_keyboard) {
    android_caps_known_ = true;
    android_has_touchscreen_ = has_touchscreen;
    android_has_keyboard_ = has_hardware_keyboard;
    refresh_device_state();
}

void TouchOverlay::refresh_device_state() {
    const bool prev_external = joystick_connected_ || keyboard_connected_;
    has_touchscreen_ = has_touchscreen_ || detect_direct_touchscreen(android_caps_known_, android_has_touchscreen_);
    joystick_connected_ = (SDL_NumJoysticks() > 0);
    keyboard_connected_ = detect_physical_keyboard(android_caps_known_, android_has_keyboard_);
    const bool has_external = joystick_connected_ || keyboard_connected_;
    if (!has_external) {
        non_touch_suppressed_ = false;
    } else if (!prev_external) {
        touch_active_ = false;
        release_all_inputs();
    }
    auto_visible_ = has_touchscreen_ && !has_external && !non_touch_suppressed_;
}

void TouchOverlay::apply_settings(int dpad_style, int opacity, int scale, int haptics) {
    (void)dpad_style;
    (void)scale;
    if (!initialized_)
        init();
    dpad_style_ = GEX_TOUCH_PAD_DPAD;
    opacity_ = std::clamp(opacity, 10, 100);
    global_scale_ = 100;
    haptics_ = std::clamp<int>(haptics, GEX_TOUCH_HAPTICS_OFF, GEX_TOUCH_HAPTICS_BOTH);
    settings_initialized_ = true;
}

void TouchOverlay::set_safe_area(int left, int top, int right, int bottom) {
    safe_insets_[0] = std::max(0, left);
    safe_insets_[1] = std::max(0, top);
    safe_insets_[2] = std::max(0, right);
    safe_insets_[3] = std::max(0, bottom);
}

void TouchOverlay::notify_non_touch_input() {
    if (edit_mode_)
        return;
    non_touch_suppressed_ = true;
    auto_visible_ = false;
    if (touch_active_) {
        touch_active_ = false;
        release_all_inputs();
    }
}

void TouchOverlay::release_all_inputs() {
    has_dir_finger_ = false;
    dir_item_id_ = -1;
    stick_nx_ = 0.0f;
    stick_ny_ = 0.0f;
    button_fingers_.clear();
    current_buttons_ = 0;
    current_dirs_ = 0;
}

bool TouchOverlay::visible() const {
    if (edit_mode_)
        return true;
    return touch_active_ || auto_visible_;
}

bool TouchOverlay::item_pressed(const TouchControlItem &item) const {
    if (edit_mode_)
        return false;
    if (is_directional(item.type))
        return has_dir_finger_ && dir_item_id_ == item.id;
    return std::any_of(button_fingers_.begin(), button_fingers_.end(),
                       [&](const FingerState &finger) { return finger.item_id == item.id; });
}

void TouchOverlay::append_render_settings(std::vector<std::uint32_t> &key) const {
    const auto append = [&](auto value) { append_render_value(key, value); };
    append(visible());
    append(edit_mode_);
    append(add_picker_open_);
    append(selected_id_);
    append(opacity_);
    append(global_scale_);
    for (int inset : safe_insets_)
        append(inset);
}

void TouchOverlay::append_item_render_key(std::vector<std::uint32_t> &key, const TouchControlItem &item) const {
    append_item_layout(key, item);
    const bool pressed = item_pressed(item);
    append_render_value(key, pressed);
    if (pressed && item.type == TouchControlType::DPad)
        append_render_value(key, current_dirs_);
    if (pressed && item.type == TouchControlType::Stick) {
        append_render_value(key, stick_nx_ == 0 ? 0.0f : stick_nx_);
        append_render_value(key, stick_ny_ == 0 ? 0.0f : stick_ny_);
    }
}

std::uint64_t TouchOverlay::render_revision() {
    render_key_scratch_.clear();
    append_render_settings(render_key_scratch_);
    for (const auto &item : items_)
        append_item_render_key(render_key_scratch_, item);
    if (render_key_ != render_key_scratch_) {
        render_key_.swap(render_key_scratch_);
        ++render_revision_;
    }
    return render_revision_;
}

SDL_Rect TouchOverlay::item_bounds(const TouchControlItem &item, int out_w, int out_h) const {
    const float cx = item_center_x(item, out_w), cy = item_center_y(item, out_h);
    const float radius = item_radius(item, out_w, out_h);
    const float text_pixel = std::max(1.5f, radius * 0.075f);
    const float half_width = std::max(radius, (std::strlen(control_label(item.type)) * 6 - 1) * text_pixel * 0.5f);
    const float half_height = std::max(radius, 7 * text_pixel * 0.5f);
    const int left = std::clamp(static_cast<int>(std::floor(cx - half_width - 2)), 0, out_w);
    const int top = std::clamp(static_cast<int>(std::floor(cy - half_height - 2)), 0, out_h);
    const int right = std::clamp(static_cast<int>(std::ceil(cx + half_width + 2)), 0, out_w);
    const int bottom = std::clamp(static_cast<int>(std::ceil(cy + half_height + 2)), 0, out_h);
    return {left, top, right - left, bottom - top};
}

void TouchOverlay::open_editor() {
    if (!initialized_)
        init();
    if (edit_mode_)
        return;
    release_all_inputs();
    saved_before_edit_ = items_;
    edit_mode_ = true;
    add_picker_open_ = false;
    selected_id_ = items_.empty() ? -1 : items_.front().id;
    dragging_ = false;
    pinching_ = false;
}

void TouchOverlay::close_editor(bool save) {
    if (!edit_mode_)
        return;
    if (save) {
        save_layout();
    } else if (!saved_before_edit_.empty()) {
        items_ = saved_before_edit_;
    }
    saved_before_edit_.clear();
    edit_mode_ = false;
    add_picker_open_ = false;
    dragging_ = false;
    pinching_ = false;
    release_all_inputs();
}

void TouchOverlay::reset_layout_to_defaults() {
    items_.clear();
    const TouchControlType dir_type =
        (dpad_style_ == GEX_TOUCH_PAD_STICK) ? TouchControlType::Stick : TouchControlType::DPad;
    items_.push_back({1, dir_type, 0.13f, 0.72f, 1.0f});
    items_.push_back({2, TouchControlType::Jump, 0.84f, 0.80f, 1.0f});
    items_.push_back({3, TouchControlType::Whip, 0.74f, 0.65f, 1.0f});
    items_.push_back({4, TouchControlType::Lash, 0.91f, 0.63f, 1.0f});
    items_.push_back({5, TouchControlType::Run, 0.83f, 0.47f, 1.0f});
    items_.push_back({6, TouchControlType::Pause, 0.50f, 0.08f, 1.0f});
}

void TouchOverlay::swap_dpad_style(int dpad_style) {
    const TouchControlType target =
        (dpad_style == GEX_TOUCH_PAD_STICK) ? TouchControlType::Stick : TouchControlType::DPad;
    const TouchControlType other =
        (dpad_style == GEX_TOUCH_PAD_STICK) ? TouchControlType::DPad : TouchControlType::Stick;
    for (auto &item : items_) {
        if (item.type == other)
            item.type = target;
    }
}

int TouchOverlay::next_item_id() const {
    int max_id = 0;
    for (const auto &item : items_)
        max_id = std::max(max_id, item.id);
    return max_id + 1;
}

void TouchOverlay::load_layout() {
    char buf[4096];
    std::size_t got = 0;
    if (!gex_platform_touch_layout_read(buf, sizeof(buf) - 1, &got) || got == 0) {
        reset_layout_to_defaults();
        return;
    }
    buf[got] = '\0';
    std::istringstream iss(buf);
    std::string line;
    if (!std::getline(iss, line) || line.rfind("v1", 0) != 0) {
        reset_layout_to_defaults();
        return;
    }
    std::vector<TouchControlItem> parsed;
    while (std::getline(iss, line)) {
        if (line.empty() || line[0] == '#')
            continue;
        std::istringstream ls(line);
        int id = 0;
        std::string tok;
        float x = 0.5f, y = 0.5f, sc = 1.0f;
        TouchControlType type{};
        if (!(ls >> id >> tok >> x >> y >> sc))
            continue;
        if (id <= 0 || !parse_type_token(tok, type))
            continue;
        TouchControlItem item{};
        item.id = id;
        item.type = type;
        item.x = std::clamp(x, 0.0f, 1.0f);
        item.y = std::clamp(y, 0.0f, 1.0f);
        item.scale = std::clamp(sc, kMinItemScale, kMaxItemScale);
        parsed.push_back(item);
    }
    if (parsed.empty()) {
        reset_layout_to_defaults();
    } else {
        items_ = std::move(parsed);
    }
}

void TouchOverlay::save_layout() const {
    std::ostringstream oss;
    oss << "v1\n";
    for (const auto &item : items_) {
        char line[128];
        std::snprintf(line, sizeof(line), "%d %s %.4f %.4f %.3f\n", item.id, type_token(item.type), item.x, item.y,
                      item.scale);
        oss << line;
    }
    const std::string data = oss.str();
    gex_platform_touch_layout_write(data.data(), data.size());
}

float TouchOverlay::safe_left(int out_w) const {
    return std::min(static_cast<float>(safe_insets_[0]), static_cast<float>(out_w) * 0.25f);
}

float TouchOverlay::safe_top(int out_h) const {
    return std::min(static_cast<float>(safe_insets_[1]), static_cast<float>(out_h) * 0.25f);
}

float TouchOverlay::safe_width(int out_w) const {
    const float w = static_cast<float>(out_w) - safe_left(out_w) -
                    std::min(static_cast<float>(safe_insets_[2]), static_cast<float>(out_w) * 0.25f);
    return std::max(1.0f, w);
}

float TouchOverlay::safe_height(int out_h) const {
    const float h = static_cast<float>(out_h) - safe_top(out_h) -
                    std::min(static_cast<float>(safe_insets_[3]), static_cast<float>(out_h) * 0.25f);
    return std::max(1.0f, h);
}

float TouchOverlay::item_center_x(const TouchControlItem &item, int out_w) const {
    return safe_left(out_w) + item.x * safe_width(out_w);
}

float TouchOverlay::item_center_y(const TouchControlItem &item, int out_h) const {
    return safe_top(out_h) + item.y * safe_height(out_h);
}

float TouchOverlay::item_radius(const TouchControlItem &item, int out_w, int out_h) const {
    const float unit = std::min(safe_width(out_w), safe_height(out_h)) / 400.0f;
    const float global = static_cast<float>(global_scale_) / 100.0f;
    return base_diameter_units(item.type) * 0.5f * unit * global * item.scale;
}

int TouchOverlay::hit_test_item(float px, float py, int out_w, int out_h, bool prefer_action) const {
    int best_id = -1;
    float best_dist_sq = 1e30f;
    for (const auto &item : items_) {
        if (prefer_action && is_directional(item.type))
            continue;
        const float cx = item_center_x(item, out_w);
        const float cy = item_center_y(item, out_h);
        const float r = item_radius(item, out_w, out_h) * (edit_mode_ ? 1.15f : 1.18f);
        const float dx = px - cx;
        const float dy = py - cy;
        const float d2 = dx * dx + dy * dy;
        if (d2 <= r * r && d2 < best_dist_sq) {
            best_dist_sq = d2;
            best_id = item.id;
        }
    }
    return best_id;
}

TouchControlItem *TouchOverlay::find_item(int id) {
    for (auto &item : items_)
        if (item.id == id)
            return &item;
    return nullptr;
}

const TouchControlItem *TouchOverlay::find_item(int id) const {
    for (const auto &item : items_)
        if (item.id == id)
            return &item;
    return nullptr;
}

void TouchOverlay::trigger_haptic(bool press) const {
    if (haptics_ == GEX_TOUCH_HAPTICS_OFF)
        return;
    if (!press && haptics_ != GEX_TOUCH_HAPTICS_BOTH)
        return;
#ifdef __ANDROID__
    gex::android::vibrate(press);
#elif defined(__EMSCRIPTEN__)
    const int ms = press ? 12 : 6;
    EM_ASM({
        if (typeof navigator !== 'undefined' && navigator.vibrate) {
            navigator.vibrate($0);
        }
    }, ms);
#endif
}

void TouchOverlay::update_directional_from_point(const TouchControlItem &item, float px, float py, int out_w,
                                                 int out_h) {
    const float cx = item_center_x(item, out_w);
    const float cy = item_center_y(item, out_h);
    const float r = std::max(1.0f, item_radius(item, out_w, out_h));
    float nx = (px - cx) / r;
    float ny = (py - cy) / r;
    const float mag = std::hypot(nx, ny);
    if (mag < kStickDeadzone) {
        stick_nx_ = 0.0f;
        stick_ny_ = 0.0f;
        current_dirs_ = 0;
        return;
    }
    if (mag > 1.0f) {
        nx /= mag;
        ny /= mag;
    }
    if (item.type == TouchControlType::DPad) {
        // Snap to 8-way directions.
        const float angle = std::atan2(ny, nx);
        const float sector = std::round(angle / (kPi * 0.25f)) * (kPi * 0.25f);
        stick_nx_ = std::cos(sector);
        stick_ny_ = std::sin(sector);
    } else {
        stick_nx_ = nx;
        stick_ny_ = ny;
    }

    std::uint32_t mask = 0;
    if (stick_ny_ < -kAxisThreshold)
        mask |= 1u << 0; // Up
    if (stick_ny_ > kAxisThreshold)
        mask |= 1u << 1; // Down
    if (stick_nx_ < -kAxisThreshold)
        mask |= 1u << 2; // Left
    if (stick_nx_ > kAxisThreshold)
        mask |= 1u << 3; // Right
    if (mask != current_dirs_ && mask != 0)
        trigger_haptic(true);
    current_dirs_ = mask;
}

void TouchOverlay::recompute_gameplay_state() {
    std::uint32_t new_buttons = 0;
    for (const auto &f : button_fingers_) {
        const TouchControlItem *item = find_item(f.item_id);
        if (!item)
            continue;
        new_buttons |= button_bit(item->type);
    }

    const std::uint32_t newly_pressed = new_buttons & ~current_buttons_;
    const std::uint32_t newly_released = current_buttons_ & ~new_buttons;
    if (newly_pressed & kBtnBitPause)
        ++pause_count_;
    if (newly_pressed != 0)
        trigger_haptic(true);
    else if (newly_released != 0)
        trigger_haptic(false);

    current_buttons_ = new_buttons;
}

void TouchOverlay::build_toolbar(int out_w, int out_h, std::vector<ToolbarRect> &out) const {
    out.clear();
    const float sl = safe_left(out_w);
    const float st = safe_top(out_h);
    const float sw = safe_width(out_w);
    const float sh = safe_height(out_h);
    const float unit = std::min(sw, sh) / 400.0f;

    const float bar_h = std::clamp(38.0f * unit, 32.0f, 56.0f);
    const float gap = std::max(4.0f, 6.0f * unit);
    const float pad = std::max(6.0f, 8.0f * unit);

    // Place at top unless selected item is in upper third.
    bool place_bottom = false;
    if (const TouchControlItem *sel = find_item(selected_id_)) {
        if (sel->y < 0.32f)
            place_bottom = true;
    }
    const float bar_y = place_bottom ? (st + sh - bar_h - pad) : (st + pad);

    const bool has_sel = find_item(selected_id_) != nullptr;
    const TouchControlItem *sel = find_item(selected_id_);
    const bool can_dec = sel && sel->scale > kMinItemScale + 0.01f;
    const bool can_inc = sel && sel->scale < kMaxItemScale - 0.01f;

    struct Spec {
        int action;
        const char *label;
        float weight;
        bool enabled;
        bool primary;
    };
    const Spec specs[] = {
        {kActAdd, "+ADD", 1.15f, true, false},
        {kActRemove, "DEL", 0.95f, has_sel, false},
        {kActScaleDown, "-", 0.65f, can_dec, false},
        {kActScaleReadout, "", 1.05f, false, false},
        {kActScaleUp, "+", 0.65f, can_inc, false},
        {kActReset, "RESET", 1.15f, true, false},
        {kActCancel, "CANCEL", 1.25f, true, false},
        {kActSave, "SAVE", 1.15f, true, true},
    };

    float total_weight = 0.0f;
    for (const auto &sp : specs)
        total_weight += sp.weight;
    const float max_bar_w = std::min(sw - 2.0f * pad, 640.0f * unit);
    const float usable_w = max_bar_w - gap * static_cast<float>(std::size(specs) - 1);
    float x = sl + (sw - max_bar_w) * 0.5f;
    for (const auto &sp : specs) {
        const float w = usable_w * (sp.weight / total_weight);
        out.push_back({{x, bar_y, w, bar_h}, sp.action, sp.label, sp.enabled, sp.primary});
        x += w + gap;
    }
}

void TouchOverlay::build_add_picker(int out_w, int out_h, std::vector<ToolbarRect> &out) const {
    out.clear();
    const float sl = safe_left(out_w);
    const float st = safe_top(out_h);
    const float sw = safe_width(out_w);
    const float sh = safe_height(out_h);
    const float unit = std::min(sw, sh) / 400.0f;

    constexpr int cols = 4;
    constexpr int rows = 2;
    const float btn_w = std::clamp(96.0f * unit, 68.0f, 150.0f);
    const float btn_h = std::clamp(44.0f * unit, 34.0f, 64.0f);
    const float gap = std::max(6.0f, 8.0f * unit);
    const float total_w = cols * btn_w + (cols - 1) * gap;
    const float total_h = rows * btn_h + (rows - 1) * gap;
    const float start_x = sl + (sw - total_w) * 0.5f;
    const float start_y = st + (sh - total_h) * 0.5f;

    struct Pick {
        int action;
        const char *label;
        bool primary;
    };
    const Pick picks[8] = {
        {kActPickBase + static_cast<int>(TouchControlType::DPad), "DPAD", false},
        {kActPickBase + static_cast<int>(TouchControlType::Stick), "STICK", false},
        {kActPickBase + static_cast<int>(TouchControlType::Jump), "JUMP", false},
        {kActPickBase + static_cast<int>(TouchControlType::Whip), "WHIP", false},
        {kActPickBase + static_cast<int>(TouchControlType::Lash), "LASH", false},
        {kActPickBase + static_cast<int>(TouchControlType::Run), "RUN", false},
        {kActPickBase + static_cast<int>(TouchControlType::Pause), "PAUSE", false},
        {kActPickCancel, "CLOSE", true},
    };
    for (int i = 0; i < 8; ++i) {
        const int r = i / cols;
        const int c = i % cols;
        const float x = start_x + static_cast<float>(c) * (btn_w + gap);
        const float y = start_y + static_cast<float>(r) * (btn_h + gap);
        out.push_back({{x, y, btn_w, btn_h}, picks[i].action, picks[i].label, true, picks[i].primary});
    }
}

void TouchOverlay::spawn_control(TouchControlType type) {
    TouchControlItem item{};
    item.id = next_item_id();
    item.type = type;
    item.x = 0.50f;
    item.y = 0.50f;
    item.scale = 1.0f;
    for (int attempt = 0; attempt < 8; ++attempt) {
        bool clash = false;
        for (const auto &other : items_) {
            if (std::fabs(other.x - item.x) < 0.05f && std::fabs(other.y - item.y) < 0.05f) {
                clash = true;
                break;
            }
        }
        if (!clash)
            break;
        item.x = std::clamp(item.x + 0.05f, 0.10f, 0.90f);
        item.y = std::clamp(item.y + 0.04f, 0.15f, 0.85f);
    }
    items_.push_back(item);
    selected_id_ = item.id;
}

void TouchOverlay::execute_toolbar_action(int action_id) {
    if (action_id >= kActPickBase && action_id < kActPickBase + 7) {
        spawn_control(static_cast<TouchControlType>(action_id - kActPickBase));
        add_picker_open_ = false;
        return;
    }
    if (action_id == kActPickCancel) {
        add_picker_open_ = false;
        return;
    }
    switch (action_id) {
    case kActAdd:
        add_picker_open_ = !add_picker_open_;
        break;
    case kActRemove:
        if (selected_id_ >= 0) {
            items_.erase(
                std::remove_if(items_.begin(), items_.end(),
                               [this](const TouchControlItem &it) { return it.id == selected_id_; }),
                items_.end());
            selected_id_ = items_.empty() ? -1 : items_.back().id;
        }
        break;
    case kActScaleDown:
        if (TouchControlItem *sel = find_item(selected_id_))
            sel->scale = std::clamp(std::round((sel->scale - 0.10f) * 10.0f) / 10.0f, kMinItemScale, kMaxItemScale);
        break;
    case kActScaleUp:
        if (TouchControlItem *sel = find_item(selected_id_))
            sel->scale = std::clamp(std::round((sel->scale + 0.10f) * 10.0f) / 10.0f, kMinItemScale, kMaxItemScale);
        break;
    case kActReset:
        reset_layout_to_defaults();
        selected_id_ = items_.empty() ? -1 : items_.front().id;
        add_picker_open_ = false;
        break;
    case kActCancel:
        close_editor(false);
        break;
    case kActSave:
        close_editor(true);
        break;
    default:
        break;
    }
}

bool TouchOverlay::handle_editor_pointer_down(std::int64_t pointer_id, float px, float py, int out_w, int out_h) {
    if (add_picker_open_) {
        std::vector<ToolbarRect> picks;
        build_add_picker(out_w, out_h, picks);
        for (const auto &b : picks) {
            if (point_in_rect(px, py, b.rect)) {
                execute_toolbar_action(b.action);
                return true;
            }
        }
        add_picker_open_ = false;
        return true;
    }

    std::vector<ToolbarRect> bar;
    build_toolbar(out_w, out_h, bar);
    for (const auto &b : bar) {
        if (b.enabled && point_in_rect(px, py, b.rect)) {
            execute_toolbar_action(b.action);
            return true;
        }
    }

    // Second finger down while dragging -> begin pinch-to-scale on selected item.
    if (dragging_ && !pinching_ && pointer_id != drag_pointer_id_) {
        if (TouchControlItem *sel = find_item(selected_id_)) {
            pinching_ = true;
            pinch_id_a_ = drag_pointer_id_;
            pinch_id_b_ = pointer_id;
            pinch_ax_ = item_center_x(*sel, out_w) - drag_offset_x_;
            pinch_ay_ = item_center_y(*sel, out_h) - drag_offset_y_;
            pinch_bx_ = px;
            pinch_by_ = py;
            pinch_start_dist_ = std::max(10.0f, std::hypot(pinch_bx_ - pinch_ax_, pinch_by_ - pinch_ay_));
            pinch_start_scale_ = sel->scale;
            return true;
        }
    }

    const int hit = hit_test_item(px, py, out_w, out_h, false);
    if (hit >= 0) {
        selected_id_ = hit;
        if (const TouchControlItem *sel = find_item(hit)) {
            dragging_ = true;
            drag_pointer_id_ = pointer_id;
            drag_offset_x_ = item_center_x(*sel, out_w) - px;
            drag_offset_y_ = item_center_y(*sel, out_h) - py;
        }
    } else {
        selected_id_ = -1;
        dragging_ = false;
    }
    return true;
}

bool TouchOverlay::handle_editor_pointer_move(std::int64_t pointer_id, float px, float py, int out_w, int out_h) {
    if (pinching_) {
        if (pointer_id == pinch_id_a_) {
            pinch_ax_ = px;
            pinch_ay_ = py;
        } else if (pointer_id == pinch_id_b_) {
            pinch_bx_ = px;
            pinch_by_ = py;
        } else {
            return true;
        }
        if (TouchControlItem *sel = find_item(selected_id_)) {
            const float dist = std::max(10.0f, std::hypot(pinch_bx_ - pinch_ax_, pinch_by_ - pinch_ay_));
            sel->scale = std::clamp(pinch_start_scale_ * (dist / pinch_start_dist_), kMinItemScale, kMaxItemScale);
        }
        return true;
    }
    if (dragging_ && pointer_id == drag_pointer_id_) {
        if (TouchControlItem *sel = find_item(selected_id_)) {
            const float sl = safe_left(out_w);
            const float st = safe_top(out_h);
            const float sw = safe_width(out_w);
            const float sh = safe_height(out_h);
            const float r = item_radius(*sel, out_w, out_h);
            const float cx = std::clamp(px + drag_offset_x_, sl + r * 0.5f, sl + sw - r * 0.5f);
            const float cy = std::clamp(py + drag_offset_y_, st + r * 0.5f, st + sh - r * 0.5f);
            sel->x = std::clamp((cx - sl) / sw, 0.0f, 1.0f);
            sel->y = std::clamp((cy - st) / sh, 0.0f, 1.0f);
        }
    }
    return true;
}

bool TouchOverlay::handle_editor_pointer_up(std::int64_t pointer_id, float, float, int, int) {
    if (pinching_ && (pointer_id == pinch_id_a_ || pointer_id == pinch_id_b_)) {
        pinching_ = false;
        dragging_ = false;
        return true;
    }
    if (dragging_ && pointer_id == drag_pointer_id_) {
        dragging_ = false;
    }
    return true;
}

bool TouchOverlay::handle_event(const SDL_Event &event, int win_w, int win_h, int out_w, int out_h) {
    if (event.type == SDL_RENDER_DEVICE_RESET) {
        release_textures();
        return false;
    }
    if (!initialized_)
        init();
    if (out_w <= 0 || out_h <= 0)
        return false;
    const float mx_scale = (win_w > 0) ? (static_cast<float>(out_w) / static_cast<float>(win_w)) : 1.0f;
    const float my_scale = (win_h > 0) ? (static_cast<float>(out_h) / static_cast<float>(win_h)) : 1.0f;

    if (edit_mode_) {
        if (event.type == SDL_KEYDOWN) {
            if (event.key.keysym.sym == SDLK_ESCAPE) {
                close_editor(false);
                return true;
            }
            return true;
        }
        if (event.type == SDL_KEYUP || event.type == SDL_TEXTINPUT)
            return true;
        if (event.type == SDL_FINGERDOWN) {
            const float px = event.tfinger.x * static_cast<float>(out_w);
            const float py = event.tfinger.y * static_cast<float>(out_h);
            return handle_editor_pointer_down(static_cast<std::int64_t>(event.tfinger.fingerId), px, py, out_w, out_h);
        }
        if (event.type == SDL_FINGERMOTION) {
            const float px = event.tfinger.x * static_cast<float>(out_w);
            const float py = event.tfinger.y * static_cast<float>(out_h);
            return handle_editor_pointer_move(static_cast<std::int64_t>(event.tfinger.fingerId), px, py, out_w, out_h);
        }
        if (event.type == SDL_FINGERUP) {
            const float px = event.tfinger.x * static_cast<float>(out_w);
            const float py = event.tfinger.y * static_cast<float>(out_h);
            return handle_editor_pointer_up(static_cast<std::int64_t>(event.tfinger.fingerId), px, py, out_w, out_h);
        }
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
            return handle_editor_pointer_down(-1000, static_cast<float>(event.button.x) * mx_scale,
                                              static_cast<float>(event.button.y) * my_scale, out_w, out_h);
        }
        if (event.type == SDL_MOUSEMOTION && (event.motion.state & SDL_BUTTON_LMASK)) {
            return handle_editor_pointer_move(-1000, static_cast<float>(event.motion.x) * mx_scale,
                                              static_cast<float>(event.motion.y) * my_scale, out_w, out_h);
        }
        if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
            return handle_editor_pointer_up(-1000, static_cast<float>(event.button.x) * mx_scale,
                                            static_cast<float>(event.button.y) * my_scale, out_w, out_h);
        }
        if (event.type == SDL_MOUSEWHEEL && event.wheel.y != 0) {
            if (TouchControlItem *sel = find_item(selected_id_)) {
                const float delta = (event.wheel.y > 0) ? 0.10f : -0.10f;
                sel->scale = std::clamp(std::round((sel->scale + delta) * 10.0f) / 10.0f, kMinItemScale, kMaxItemScale);
            }
            return true;
        }
        return false;
    }

    // Gameplay mode: handle multi-touch SDL_FINGER* events.
    if (event.type == SDL_FINGERDOWN) {
        touch_active_ = true;
        non_touch_suppressed_ = false;
        const float px = event.tfinger.x * static_cast<float>(out_w);
        const float py = event.tfinger.y * static_cast<float>(out_h);
        const SDL_FingerID fid = event.tfinger.fingerId;
        const int hit = hit_test_item(px, py, out_w, out_h, false);
        if (hit >= 0) {
            const TouchControlItem *item = find_item(hit);
            if (item && is_directional(item->type)) {
                if (!has_dir_finger_) {
                    has_dir_finger_ = true;
                    dir_finger_id_ = fid;
                    dir_item_id_ = hit;
                    update_directional_from_point(*item, px, py, out_w, out_h);
                }
            } else if (item) {
                button_fingers_.push_back({fid, px, py, hit});
                recompute_gameplay_state();
            }
        }
        return true;
    }
    if (event.type == SDL_FINGERMOTION) {
        const float px = event.tfinger.x * static_cast<float>(out_w);
        const float py = event.tfinger.y * static_cast<float>(out_h);
        const SDL_FingerID fid = event.tfinger.fingerId;
        if (has_dir_finger_ && dir_finger_id_ == fid) {
            if (const TouchControlItem *item = find_item(dir_item_id_))
                update_directional_from_point(*item, px, py, out_w, out_h);
            return true;
        }
        for (auto &f : button_fingers_) {
            if (f.id == fid) {
                f.x = px;
                f.y = py;
                // Allow thumb-rolling across action buttons.
                f.item_id = hit_test_item(px, py, out_w, out_h, true);
                recompute_gameplay_state();
                return true;
            }
        }
        return true;
    }
    if (event.type == SDL_FINGERUP) {
        const SDL_FingerID fid = event.tfinger.fingerId;
        if (has_dir_finger_ && dir_finger_id_ == fid) {
            has_dir_finger_ = false;
            dir_item_id_ = -1;
            stick_nx_ = 0.0f;
            stick_ny_ = 0.0f;
            if (current_dirs_ != 0)
                trigger_haptic(false);
            current_dirs_ = 0;
            return true;
        }
        const auto old_size = button_fingers_.size();
        button_fingers_.erase(
            std::remove_if(button_fingers_.begin(), button_fingers_.end(),
                           [fid](const FingerState &f) { return f.id == fid; }),
            button_fingers_.end());
        if (button_fingers_.size() != old_size)
            recompute_gameplay_state();
        return true;
    }

    return false;
}

bool TouchOverlay::is_skip_pressed() {
    if (current_buttons_ != 0)
        return true;
    if (pause_count_ != seen_pause_count_) {
        seen_pause_count_ = pause_count_;
        return true;
    }
    return false;
}

void TouchOverlay::merge_input(bool sample_primary, InputFrame &frame) {
    if (edit_mode_)
        return;

    const std::uint32_t t_btn = current_buttons_;
    const std::uint32_t t_dir = current_dirs_;
    const std::uint32_t t_btn_pressed = t_btn & ~prev_buttons_;
    const std::uint32_t t_dir_pressed = t_dir & ~prev_dirs_;
    prev_buttons_ = t_btn;
    prev_dirs_ = t_dir;

    std::uint32_t bits = 0;
    if (t_dir & (1u << 0))
        bits |= action(Action::Up);
    if (t_dir & (1u << 1))
        bits |= action(Action::Down);
    if (t_dir & (1u << 2))
        bits |= action(Action::Left);
    if (t_dir & (1u << 3))
        bits |= action(Action::Right);

    if (t_btn & kBtnBitJump)
        bits |= action(Action::Jump);
    if (t_btn & kBtnBitWhip)
        bits |= action(Action::Whip);
    if (t_btn & kBtnBitLash)
        bits |= action(Action::Lash);
    if (t_btn & kBtnBitRun)
        bits |= action(Action::Run);

    if (sample_primary)
        frame.primary |= bits;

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

    const bool pause_triggered = (pause_count_ != seen_pause_count_);
    seen_pause_count_ = pause_count_;
    if (pause_triggered) {
        apply_pause_input(frame);
    } else if ((t_btn_pressed & kBtnBitJump) != 0 && frame.character == 0) {
        frame.character = '\r';
    }
}

void TouchOverlay::release_textures() {
    for (SDL_Texture *&tex : action_icons_) {
        if (tex) {
            SDL_DestroyTexture(tex);
            tex = nullptr;
        }
    }
    icon_renderer_ = nullptr;
}

SDL_Texture *TouchOverlay::get_action_icon(SDL_Renderer *r, TouchControlType type) {
    int idx = -1;
    const std::uint8_t *rle = nullptr;
    std::size_t rle_len = 0;
    switch (type) {
    case TouchControlType::Jump:
        idx = 0;
        rle = kTouchIconJumpRle;
        rle_len = sizeof(kTouchIconJumpRle);
        break;
    case TouchControlType::Whip:
        idx = 1;
        rle = kTouchIconWhipRle;
        rle_len = sizeof(kTouchIconWhipRle);
        break;
    case TouchControlType::Lash:
        idx = 2;
        rle = kTouchIconLashRle;
        rle_len = sizeof(kTouchIconLashRle);
        break;
    case TouchControlType::Run:
        idx = 3;
        rle = kTouchIconRunRle;
        rle_len = sizeof(kTouchIconRunRle);
        break;
    default:
        return nullptr;
    }

    if (icon_renderer_ != r) {
        release_textures();
        icon_renderer_ = r;
    }
    if (action_icons_[idx])
        return action_icons_[idx];

    constexpr std::size_t kPixels = static_cast<std::size_t>(kTouchIconSize) * static_cast<std::size_t>(kTouchIconSize);
    std::vector<std::uint8_t> rgba(kPixels * 4u, 0u);
    std::size_t out_px = 0;
    std::size_t i = 0;
    while (i < rle_len && out_px < kPixels) {
        const std::uint8_t c = rle[i++];
        if (c < 128u) {
            const std::size_t count = static_cast<std::size_t>(c) + 1u;
            for (std::size_t k = 0; k < count && i < rle_len && out_px < kPixels; ++k, ++i, ++out_px) {
                rgba[out_px * 4u + 0u] = 255u;
                rgba[out_px * 4u + 1u] = 255u;
                rgba[out_px * 4u + 2u] = 255u;
                rgba[out_px * 4u + 3u] = rle[i];
            }
        } else {
            if (i >= rle_len)
                break;
            const std::size_t count = static_cast<std::size_t>(c - 128u) + 2u;
            const std::uint8_t a = rle[i++];
            for (std::size_t k = 0; k < count && out_px < kPixels; ++k, ++out_px) {
                rgba[out_px * 4u + 0u] = 255u;
                rgba[out_px * 4u + 1u] = 255u;
                rgba[out_px * 4u + 2u] = 255u;
                rgba[out_px * 4u + 3u] = a;
            }
        }
    }

    SDL_Texture *tex =
        SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, kTouchIconSize, kTouchIconSize);
    if (!tex)
        return nullptr;
    SDL_UpdateTexture(tex, nullptr, rgba.data(), kTouchIconSize * 4);
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
    action_icons_[idx] = tex;
    return tex;
}

void TouchOverlay::render(SDL_Renderer *r, int out_w, int out_h) {
    render(r, out_w, out_h, {});
}

void TouchOverlay::render_dpad_frame(SDL_Renderer *r, const TouchControlItem &item, int out_w, int out_h) {
    const float cx = item_center_x(item, out_w), cy = item_center_y(item, out_h);
    const float rad = item_radius(item, out_w, out_h);
    const bool pressed = item_pressed(item);
    const SDL_Color stroke_col = edit_mode_ && item.id == selected_id_ ? SDL_Color{90, 240, 255, 255}
                                 : pressed                             ? SDL_Color{170, 255, 170, 240}
                                                                       : SDL_Color{190, 210, 198, 185};
    const float alpha_factor = edit_mode_ ? 0.92f : (static_cast<float>(opacity_) / 100.0f);
    draw_ring(r, cx, cy, rad - std::max(1.5f, rad * 0.045f), rad, scale_alpha(stroke_col, alpha_factor), 36);

    const float arm_w = rad * 0.56f;
    const float arm_len = rad * 0.84f;
    const SDL_Color cross_col = scale_alpha({48, 60, 52, 215}, alpha_factor);
    draw_filled_rect(r, {cx - arm_w * 0.5f, cy - arm_len, arm_w, arm_len * 2.0f}, cross_col);
    draw_filled_rect(r, {cx - arm_len, cy - arm_w * 0.5f, arm_len * 2.0f, arm_w}, cross_col);
}

void TouchOverlay::render_dpad_arrows(SDL_Renderer *r, const TouchControlItem &item, int out_w, int out_h) {
    const float cx = item_center_x(item, out_w), cy = item_center_y(item, out_h);
    const float rad = item_radius(item, out_w, out_h);
    const bool pressed = item_pressed(item);
    const float alpha_factor = edit_mode_ ? 0.92f : (static_cast<float>(opacity_) / 100.0f);
    const float arrow_r = rad * 0.62f;
    const float arrow_sz = rad * 0.16f;
    auto arrow_col = [&](unsigned bit) {
        const bool active = pressed && ((current_dirs_ & (1u << bit)) != 0);
        return scale_alpha(active ? SDL_Color{140, 255, 140, 255} : SDL_Color{220, 236, 224, 215}, alpha_factor);
    };
    draw_triangle(r, cx, cy - arrow_r - arrow_sz, cx - arrow_sz, cy - arrow_r + arrow_sz * 0.5f, cx + arrow_sz,
                  cy - arrow_r + arrow_sz * 0.5f, arrow_col(0));
    draw_triangle(r, cx, cy + arrow_r + arrow_sz, cx - arrow_sz, cy + arrow_r - arrow_sz * 0.5f, cx + arrow_sz,
                  cy + arrow_r - arrow_sz * 0.5f, arrow_col(1));
    draw_triangle(r, cx - arrow_r - arrow_sz, cy, cx - arrow_r + arrow_sz * 0.5f, cy - arrow_sz,
                  cx - arrow_r + arrow_sz * 0.5f, cy + arrow_sz, arrow_col(2));
    draw_triangle(r, cx + arrow_r + arrow_sz, cy, cx + arrow_r - arrow_sz * 0.5f, cy - arrow_sz,
                  cx + arrow_r - arrow_sz * 0.5f, cy + arrow_sz, arrow_col(3));
}

void TouchOverlay::render(SDL_Renderer *r, int out_w, int out_h,
                          const std::function<void(const TouchControlItem &, DPadLayer)> &capture_dpad_background) {
    if (!r || out_w <= 0 || out_h <= 0 || !visible())
        return;

    Uint8 prev_r = 0, prev_g = 0, prev_b = 0, prev_a = 255;
    SDL_GetRenderDrawColor(r, &prev_r, &prev_g, &prev_b, &prev_a);
    SDL_BlendMode prev_blend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(r, &prev_blend);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    const float alpha_factor = edit_mode_ ? 0.92f : (static_cast<float>(opacity_) / 100.0f);

    // Edit-mode dim backdrop + alignment grid.
    if (edit_mode_) {
        draw_filled_rect(r, {0.0f, 0.0f, static_cast<float>(out_w), static_cast<float>(out_h)}, {8, 14, 10, 130});
        const float sl = safe_left(out_w);
        const float st = safe_top(out_h);
        const float sw = safe_width(out_w);
        const float sh = safe_height(out_h);
        SDL_SetRenderDrawColor(r, 255, 255, 255, 28);
        for (int i = 1; i < 12; ++i) {
            const float gx = sl + sw * (static_cast<float>(i) / 12.0f);
            SDL_RenderDrawLineF(r, gx, st, gx, st + sh);
        }
        for (int i = 1; i < 8; ++i) {
            const float gy = st + sh * (static_cast<float>(i) / 8.0f);
            SDL_RenderDrawLineF(r, sl, gy, sl + sw, gy);
        }
    }

    // Draw each control.
    for (const auto &item : items_) {
        if (!edit_mode_ && SDL_RenderIsClipEnabled(r)) {
            SDL_Rect clip;
            SDL_RenderGetClipRect(r, &clip);
            const auto bounds = item_bounds(item, out_w, out_h);
            if (!SDL_HasIntersection(&clip, &bounds))
                continue;
        }
        const float cx = item_center_x(item, out_w);
        const float cy = item_center_y(item, out_h);
        const float rad = item_radius(item, out_w, out_h);
        const bool selected = edit_mode_ && (item.id == selected_id_);

        const bool pressed = item_pressed(item);

        const SDL_Color base_fill = pressed ? SDL_Color{78, 168, 92, 210} : SDL_Color{28, 36, 32, 175};
        const SDL_Color stroke_col =
            selected ? SDL_Color{90, 240, 255, 255}
                     : (pressed ? SDL_Color{170, 255, 170, 240} : SDL_Color{190, 210, 198, 185});

        if (item.type == TouchControlType::DPad) {
            draw_filled_circle(r, cx, cy, rad, scale_alpha({20, 28, 24, 145}, alpha_factor), 36);
            if (capture_dpad_background && !edit_mode_)
                capture_dpad_background(item, DPadLayer::disc);
            render_dpad_frame(r, item, out_w, out_h);
            if (capture_dpad_background && !edit_mode_)
                capture_dpad_background(item, pressed ? DPadLayer::pressed : DPadLayer::released);
            render_dpad_arrows(r, item, out_w, out_h);
        } else if (item.type == TouchControlType::Stick) {
            draw_filled_circle(r, cx, cy, rad, scale_alpha({20, 28, 24, 145}, alpha_factor), 36);
            draw_ring(r, cx, cy, rad - std::max(1.5f, rad * 0.045f), rad, scale_alpha(stroke_col, alpha_factor), 36);
            const float knob_r = rad * 0.44f;
            const float travel = rad * 0.50f;
            const float kx = cx + (pressed ? stick_nx_ * travel : 0.0f);
            const float ky = cy + (pressed ? stick_ny_ * travel : 0.0f);
            draw_filled_circle(r, kx, ky, knob_r, scale_alpha(base_fill, alpha_factor), 28);
            draw_ring(r, kx, ky, knob_r - std::max(1.5f, knob_r * 0.08f), knob_r,
                      scale_alpha({210, 232, 218, 220}, alpha_factor), 28);
        } else if (item.type == TouchControlType::Pause) {
            draw_filled_circle(r, cx, cy, rad, scale_alpha(base_fill, alpha_factor), 28);
            draw_ring(r, cx, cy, rad - std::max(1.5f, rad * 0.08f), rad, scale_alpha(stroke_col, alpha_factor), 28);
            const float bw = rad * 0.24f;
            const float bh = rad * 0.86f;
            const float bg = rad * 0.16f;
            const SDL_Color icon = scale_alpha({240, 248, 242, 240}, alpha_factor);
            draw_filled_rect(r, {cx - bg - bw, cy - bh * 0.5f, bw, bh}, icon);
            draw_filled_rect(r, {cx + bg, cy - bh * 0.5f, bw, bh}, icon);
        } else {
            draw_filled_circle(r, cx, cy, rad, scale_alpha(base_fill, alpha_factor), 28);
            draw_ring(r, cx, cy, rad - std::max(1.5f, rad * 0.075f), rad, scale_alpha(stroke_col, alpha_factor), 28);
            const SDL_Color icon_col = scale_alpha({242, 250, 244, 245}, alpha_factor);
            if (SDL_Texture *tex = get_action_icon(r, item.type)) {
                SDL_SetTextureColorMod(tex, icon_col.r, icon_col.g, icon_col.b);
                SDL_SetTextureAlphaMod(tex, icon_col.a);
                const float icon_sz = rad * 1.40f;
                const SDL_FRect dst{cx - icon_sz * 0.5f, cy - icon_sz * 0.5f, icon_sz, icon_sz};
                SDL_RenderCopyF(r, tex, nullptr, &dst);
            } else {
                const float px_sz = std::max(1.5f, rad * 0.075f);
                draw_text_centered(r, control_label(item.type), cx, cy, px_sz, icon_col);
            }
        }

        if (selected) {
            draw_ring(r, cx, cy, rad + 2.0f, rad + std::max(4.0f, rad * 0.08f), {90, 240, 255, 220}, 36);
        }
    }

    // Editor toolbar and Add-control picker.
    if (edit_mode_) {
        std::vector<ToolbarRect> bar;
        build_toolbar(out_w, out_h, bar);
        if (!bar.empty()) {
            const float pad = 5.0f;
            const SDL_FRect bg{bar.front().rect.x - pad, bar.front().rect.y - pad,
                               (bar.back().rect.x + bar.back().rect.w - bar.front().rect.x) + pad * 2.0f,
                               bar.front().rect.h + pad * 2.0f};
            draw_filled_rect(r, bg, {14, 22, 18, 232});
            draw_outline_rect(r, bg, 1.5f, {120, 180, 140, 200});
        }
        char scale_buf[16] = "--";
        if (const TouchControlItem *sel = find_item(selected_id_)) {
            std::snprintf(scale_buf, sizeof(scale_buf), "%d%%", static_cast<int>(std::lround(sel->scale * 100.0f)));
        }
        for (const auto &b : bar) {
            const char *lbl = (b.action == kActScaleReadout) ? scale_buf : b.label;
            if (b.action != kActScaleReadout) {
                const SDL_Color fill = b.primary ? SDL_Color{46, 138, 66, 240}
                                                 : (b.enabled ? SDL_Color{38, 52, 44, 230} : SDL_Color{24, 30, 26, 170});
                draw_filled_rect(r, b.rect, fill);
                draw_outline_rect(r, b.rect, 1.0f,
                                  b.enabled ? SDL_Color{150, 195, 165, 200} : SDL_Color{80, 95, 86, 140});
            }
            const float px_sz = std::max(1.5f, b.rect.h * 0.055f);
            const SDL_Color txt =
                (b.action == kActScaleReadout || b.enabled) ? SDL_Color{242, 250, 244, 255}
                                                            : SDL_Color{130, 145, 136, 180};
            draw_text_centered(r, lbl, b.rect.x + b.rect.w * 0.5f, b.rect.y + b.rect.h * 0.5f, px_sz, txt);
        }

        if (add_picker_open_) {
            std::vector<ToolbarRect> picks;
            build_add_picker(out_w, out_h, picks);
            if (!picks.empty()) {
                float min_x = picks[0].rect.x, min_y = picks[0].rect.y;
                float max_x = picks[0].rect.x + picks[0].rect.w, max_y = picks[0].rect.y + picks[0].rect.h;
                for (const auto &p : picks) {
                    min_x = std::min(min_x, p.rect.x);
                    min_y = std::min(min_y, p.rect.y);
                    max_x = std::max(max_x, p.rect.x + p.rect.w);
                    max_y = std::max(max_y, p.rect.y + p.rect.h);
                }
                const float pad = 12.0f;
                const SDL_FRect modal{min_x - pad, min_y - pad, (max_x - min_x) + pad * 2.0f,
                                      (max_y - min_y) + pad * 2.0f};
                draw_filled_rect(r, modal, {14, 22, 18, 245});
                draw_outline_rect(r, modal, 2.0f, {130, 210, 150, 230});
            }
            for (const auto &p : picks) {
                const SDL_Color fill = p.primary ? SDL_Color{120, 48, 48, 235} : SDL_Color{38, 60, 48, 235};
                draw_filled_rect(r, p.rect, fill);
                draw_outline_rect(r, p.rect, 1.5f, {160, 210, 175, 220});
                const float px_sz = std::max(1.5f, p.rect.h * 0.055f);
                draw_text_centered(r, p.label, p.rect.x + p.rect.w * 0.5f, p.rect.y + p.rect.h * 0.5f, px_sz,
                                   {244, 252, 246, 255});
            }
        }
    }

    SDL_SetRenderDrawColor(r, prev_r, prev_g, prev_b, prev_a);
    SDL_SetRenderDrawBlendMode(r, prev_blend);
}

TouchOverlayRaster::~TouchOverlayRaster() {
    reset();
}

void TouchOverlayRaster::reset() {
    if (renderer_ && overlay_.icon_renderer_ == renderer_)
        overlay_.release_textures();
    if (renderer_)
        SDL_DestroyRenderer(renderer_);
    if (surface_)
        SDL_FreeSurface(surface_);
    renderer_ = nullptr;
    surface_ = nullptr;
    revision_ = 0;
    settings_key_.clear();
    item_keys_.clear();
    control_cache_.clear();
    cached_pixels_ = 0;
    frame_ = {};
}

const TouchOverlayRaster::Frame &TouchOverlayRaster::paint(int width, int height) {
    using DPadLayer = TouchOverlay::DPadLayer;
    frame_.dirty.clear();
    frame_.pixels = nullptr;
    frame_.revision = 0;
    frame_.previous_revision = revision_;
    if (width <= 0 || height <= 0 || (!overlay_.visible() && !overlay_.editing()))
        return frame_;
    if (!surface_ || surface_->w != width || surface_->h != height) {
        reset();
        surface_ = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
        if (surface_)
            renderer_ = SDL_CreateSoftwareRenderer(surface_);
        if (!renderer_) {
            reset();
            return frame_;
        }
    }
    frame_.pixels = static_cast<const std::uint32_t *>(surface_->pixels);
    frame_.revision = overlay_.render_revision();
    if (frame_.revision == revision_)
        return frame_;

    std::vector<std::uint32_t> settings;
    overlay_.append_render_settings(settings);
    for (const auto &item : overlay_.items_)
        append_item_layout(settings, item);
    const bool full = !revision_ || settings != settings_key_ || overlay_.editing();
    std::vector<SDL_Rect> bounds;
    item_keys_.resize(overlay_.items_.size());
    for (std::size_t i = 0; i < overlay_.items_.size(); ++i) {
        const auto &item = overlay_.items_[i];
        bounds.push_back(overlay_.item_bounds(item, width, height));
        std::vector<std::uint32_t> key;
        overlay_.append_item_render_key(key, item);
        if (!full && key != item_keys_[i] && bounds.back().w && bounds.back().h)
            frame_.dirty.push_back(bounds.back());
        item_keys_[i] = std::move(key);
    }
    if (full) {
        frame_.dirty = {{0, 0, width, height}};
        control_cache_.clear();
        cached_pixels_ = 0;
    } else {
        expand_control_regions(frame_.dirty, bounds);
    }
    const auto region_key = [&](const SDL_Rect &region) {
        std::vector<std::uint32_t> key;
        for (std::size_t i = 0; i < bounds.size(); ++i)
            if (SDL_HasIntersection(&region, &bounds[i])) {
                key.push_back(static_cast<std::uint32_t>(item_keys_[i].size()));
                key.insert(key.end(), item_keys_[i].begin(), item_keys_[i].end());
            }
        return key;
    };
    const auto isolated_dpad = [&](const SDL_Rect &region) {
        for (std::size_t i = 0; i < bounds.size(); ++i) {
            const auto &item = overlay_.items_[i];
            if (item.type != TouchControlType::DPad || !SDL_RectEquals(&region, &bounds[i]))
                continue;
            bool isolated = true;
            for (std::size_t j = 0; j < bounds.size(); ++j)
                if (i != j && SDL_HasIntersection(&region, &bounds[j])) {
                    isolated = false;
                    break;
                }
            if (isolated)
                return static_cast<int>(i);
        }
        return -1;
    };
    const auto remember = [&](const SDL_Rect &region, std::vector<std::uint32_t> key, int dpad_background = -1,
                              DPadLayer layer = DPadLayer::disc) {
        constexpr std::size_t pixel_budget = 8 * 1024 * 1024 / sizeof(std::uint32_t);
        const auto count = static_cast<std::size_t>(region.w) * region.h;
        if (count > pixel_budget)
            return;
        if (dpad_background < 0) {
            if (isolated_dpad(region) >= 0)
                return;
            std::size_t background_pixels = 0, backgrounds = 0;
            for (const auto &image : control_cache_)
                if (image.dpad_index >= 0) {
                    background_pixels += image.pixels.size();
                    ++backgrounds;
                }
            if (background_pixels + count > pixel_budget || backgrounds >= 32)
                return;
        }
        while (!control_cache_.empty() && (cached_pixels_ + count > pixel_budget || control_cache_.size() >= 32)) {
            auto oldest = std::find_if(control_cache_.begin(), control_cache_.end(),
                                       [](const CachedRegion &image) { return image.dpad_index < 0; });
            if (oldest == control_cache_.end())
                oldest = control_cache_.begin();
            cached_pixels_ -= oldest->pixels.size();
            control_cache_.erase(oldest);
        }
        CachedRegion cached{region, std::move(key), std::vector<std::uint32_t>(count), dpad_background, layer};
        for (int y = 0; y < region.h; ++y)
            std::memcpy(cached.pixels.data() + y * region.w,
                        static_cast<const std::uint8_t *>(surface_->pixels) + (region.y + y) * surface_->pitch +
                            region.x * sizeof(std::uint32_t),
                        region.w * sizeof(std::uint32_t));
        cached_pixels_ += count;
        control_cache_.push_back(std::move(cached));
    };
    const auto restore = [&](const CachedRegion &image) {
        const auto &rect = image.bounds;
        for (int y = 0; y < rect.h; ++y)
            std::memcpy(static_cast<std::uint8_t *>(surface_->pixels) + (rect.y + y) * surface_->pitch +
                            rect.x * sizeof(std::uint32_t),
                        image.pixels.data() + y * rect.w, rect.w * sizeof(std::uint32_t));
    };
    const auto repaint = [&](const SDL_Rect &rect) {
        SDL_RenderSetClipRect(renderer_, &rect);
        SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 0);
        SDL_RenderFillRect(renderer_, &rect);
        overlay_.render(renderer_, width, height, [&](const TouchControlItem &item, DPadLayer layer) {
            const auto background = overlay_.item_bounds(item, width, height);
            const int dpad = isolated_dpad(background);
            if (dpad >= 0 && std::none_of(control_cache_.begin(), control_cache_.end(), [&](const CachedRegion &image) {
                    return image.dpad_index == dpad && image.layer == layer;
                })) {
                SDL_RenderFlush(renderer_);
                remember(background, {}, dpad, layer);
            }
        });
        SDL_RenderFlush(renderer_);
    };
    for (const auto &dirty : frame_.dirty) {
        auto key = region_key(dirty);
        const auto cached = std::find_if(control_cache_.begin(), control_cache_.end(), [&](const CachedRegion &image) {
            return image.dpad_index < 0 && SDL_RectEquals(&dirty, &image.bounds) && image.key == key;
        });
        if (!full && cached != control_cache_.end()) {
            restore(*cached);
            std::rotate(cached, cached + 1, control_cache_.end());
            continue;
        }
        const int dpad = full ? -1 : isolated_dpad(dirty);
        const auto layer =
            dpad >= 0 && overlay_.item_pressed(overlay_.items_[dpad]) ? DPadLayer::pressed : DPadLayer::released;
        const auto find_background = [&](DPadLayer wanted) {
            return std::find_if(control_cache_.begin(), control_cache_.end(), [&](const CachedRegion &image) {
                return dpad >= 0 && image.dpad_index == dpad && image.layer == wanted &&
                       SDL_RectEquals(&dirty, &image.bounds);
            });
        };
        auto variant = find_background(layer);
        if (variant == control_cache_.end())
            variant = find_background(DPadLayer::disc);
        if (variant != control_cache_.end()) {
            const bool needs_frame = variant->layer == DPadLayer::disc;
            restore(*variant);
            SDL_RenderSetClipRect(renderer_, &dirty);
            SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
            if (needs_frame) {
                overlay_.render_dpad_frame(renderer_, overlay_.items_[dpad], width, height);
                SDL_RenderFlush(renderer_);
                remember(dirty, {}, dpad, layer);
            }
            overlay_.render_dpad_arrows(renderer_, overlay_.items_[dpad], width, height);
            SDL_RenderFlush(renderer_);
        } else {
            repaint(dirty);
        }
        if (!full)
            remember(dirty, std::move(key));
    }
    SDL_RenderSetClipRect(renderer_, nullptr);
    SDL_RenderPresent(renderer_);
    if (full && !overlay_.editing()) {
        auto regions = bounds;
        expand_control_regions(regions, bounds);
        for (const auto &region : regions)
            remember(region, region_key(region));
    }
    settings_key_ = std::move(settings);
    revision_ = frame_.revision;
    return frame_;
}

} // namespace gex::sdl

extern "C" {

void gex_touch_apply_settings(int dpad_style, int opacity, int scale, int haptics) {
    gex::sdl::touch_overlay().apply_settings(dpad_style, opacity, scale, haptics);
}

void gex_touch_open_editor(void) {
    gex::sdl::touch_overlay().open_editor();
}

int gex_touch_is_skip_pressed(void) {
    return gex::sdl::touch_overlay().is_skip_pressed() ? 1 : 0;
}

} // extern "C"
