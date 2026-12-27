#include "gex/game/settings.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/platform/audio.h"
#include "gex/platform/video.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace {

constexpr std::uint32_t kSettingsVersionV1 = 1u;
constexpr std::uint32_t kSettingsVersionV2 = 2u;
constexpr std::uint32_t kSettingsVersionV3 = 3u;
constexpr std::uint32_t kSettingsVersionV4 = 4u;
constexpr std::uint32_t kSettingsVersionV5 = 5u;
constexpr std::uint32_t kSettingsVersionV6 = 6u;
constexpr std::uint32_t kSettingsVersionV7 = 7u;
constexpr std::uint32_t kSettingsVersionV8 = 8u;
constexpr std::uint32_t kSettingsVersionV9 = 9u;
constexpr std::uint32_t kSettingsVersionV10 = 10u;
constexpr std::uint32_t kSettingsVersionV11 = 11u;
constexpr std::uint32_t kSettingsVersionV12 = 12u;
constexpr std::uint32_t kSettingsVersionV13 = 13u;
constexpr std::uint32_t kSettingsVersionV14 = 14u;
constexpr std::uint32_t kSettingsVersionV15 = 15u;
constexpr std::size_t kSettingsFileSizeV1 = 4 + 4 + 10 * 4 + 4;  // 52 bytes
constexpr std::size_t kSettingsFileSizeV2 = 4 + 4 + 11 * 4 + 4;  // 56 bytes
constexpr std::size_t kSettingsFileSizeV3 = 4 + 4 + 12 * 4 + 4;  // 60 bytes
constexpr std::size_t kSettingsFileSizeV4 = 4 + 4 + 17 * 4 + 4;  // 80 bytes
constexpr std::size_t kSettingsFileSizeV5 = 4 + 4 + 18 * 4 + 4;  // 84 bytes
constexpr std::size_t kSettingsFileSizeV6 = 4 + 4 + 19 * 4 + 4;  // 88 bytes
constexpr std::size_t kSettingsFileSizeV7 = 4 + 4 + 21 * 4 + 4;  // 96 bytes
constexpr std::size_t kSettingsFileSizeV8 = 4 + 4 + 22 * 4 + 4;  // 100 bytes
constexpr std::size_t kSettingsFileSizeV9 = 4 + 4 + 23 * 4 + 4;  // 104 bytes
constexpr std::size_t kSettingsFileSizeV10 = 4 + 4 + 24 * 4 + 4; // 108 bytes
constexpr std::size_t kSettingsBindingsPayloadSize =
    static_cast<std::size_t>(GEX_BIND_ACTION_COUNT) * GEX_BIND_MAX_SLOTS * 2 * 2 + 3 * 4;         // 252 bytes
constexpr std::size_t kSettingsFileSizeV11 = kSettingsFileSizeV10 + kSettingsBindingsPayloadSize; // 360 bytes
constexpr std::size_t kControllerPayloadSize = GEX_BIND_ACTION_COUNT * GEX_BIND_MAX_SLOTS * 2 + 3 * 4;
constexpr std::size_t kSettingsFileSizeV12 =
    kSettingsFileSizeV11 + (GEX_CONTROLLER_PROFILE_COUNT - 1) * kControllerPayloadSize;
constexpr std::size_t kSettingsFileSizeV14 =
    kSettingsFileSizeV12 + GEX_CONTROLLER_PROFILE_COUNT * GEX_BIND_ACTION_COUNT * GEX_BIND_MAX_SLOTS * 2;
constexpr std::size_t kSettingsFileSizeV15 = kSettingsFileSizeV14 + 4;
static_assert(kSettingsFileSizeV15 == GEX_SETTINGS_FILE_SIZE);

constexpr int default_renderer_api() {
#if defined(GEX_HAVE_BGFX) && !defined(GEX_DEFAULT_SOFTWARE_RENDERER)
    return static_cast<int>(gex::GraphicsApi::automatic);
#else
    return static_cast<int>(gex::GraphicsApi::software);
#endif
}

int default_aspect_ratio() {
#ifdef __DREAMCAST__
    return GEX_ASPECT_ORIGINAL;
#else
    return GEX_ASPECT_DISPLAY;
#endif
}

bool g_settings_initialized = false;
GexSettings g_settings = {
    GEX_OUTPUT_FULLSCREEN_WINDOW, // output_mode
#ifdef __DREAMCAST__
    GEX_ASPECT_ORIGINAL, // aspect_ratio
#else
    GEX_ASPECT_DISPLAY, // aspect_ratio
#endif
    GEX_SCALING_NEAREST,     // scaling_filter
    1,                       // framerate_60
    1,                       // vsync
    100,                     // master_volume
    100,                     // music_volume
    100,                     // sfx_volume
    1,                       // company_logos
    1,                       // intro
    1,                       // hints_in_levels
    1,                       // hints_on_level_map
    GEX_TOUCH_PAD_DPAD,      // touch_dpad_style
    70,                      // touch_opacity
    100,                     // touch_scale
    GEX_TOUCH_HAPTICS_PRESS, // touch_haptics
    1,                       // avoid_notch
    3,                       // windowed_scale
    GEX_UPSCALE_NONE,        // upscale_filter
    GEX_IMAGE_FIT_FIT,       // image_fit
    0,                       // deband
    1,                       // pause_on_controller_disconnect
    0,                       // performance_overlay
    {},                      // bindings (populated by set_defaults)
    60,                      // dreamcast_refresh_hz
    {},                      // controller_profiles
    default_renderer_api(),
};

void write_u16(std::uint8_t *dst, std::uint16_t v) {
    dst[0] = static_cast<std::uint8_t>(v & 0xffu);
    dst[1] = static_cast<std::uint8_t>((v >> 8) & 0xffu);
}

std::uint16_t read_u16(const std::uint8_t *src) {
    return static_cast<std::uint16_t>(src[0]) | static_cast<std::uint16_t>(static_cast<std::uint16_t>(src[1]) << 8);
}

void write_u32(std::uint8_t *dst, std::uint32_t v) {
    dst[0] = static_cast<std::uint8_t>(v & 0xffu);
    dst[1] = static_cast<std::uint8_t>((v >> 8) & 0xffu);
    dst[2] = static_cast<std::uint8_t>((v >> 16) & 0xffu);
    dst[3] = static_cast<std::uint8_t>((v >> 24) & 0xffu);
}

std::uint32_t read_u32(const std::uint8_t *src) {
    return static_cast<std::uint32_t>(src[0]) | (static_cast<std::uint32_t>(src[1]) << 8) |
           (static_cast<std::uint32_t>(src[2]) << 16) | (static_cast<std::uint32_t>(src[3]) << 24);
}

std::uint32_t fnv1a_32(const std::uint8_t *data, std::size_t len) {
    std::uint32_t h = 2166136261u;
    for (std::size_t i = 0; i < len; ++i) {
        h ^= data[i];
        h *= 16777619u;
    }
    return h;
}

const std::uint8_t *read_controller_bindings(const std::uint8_t *p, GexInputBindings &bindings, bool wide) {
    for (auto &action : bindings.pad)
        for (auto &slot : action) {
            slot = wide ? read_u32(p) : read_u16(p);
            p += wide ? 4 : 2;
        }
    bindings.pad_deadzone = static_cast<std::int32_t>(read_u32(p));
    bindings.pad_stick_as_dpad = static_cast<std::int32_t>(read_u32(p + 4));
    bindings.pad_trigger_threshold = static_cast<std::int32_t>(read_u32(p + 8));
    return p + 12;
}

std::uint8_t *write_controller_bindings(std::uint8_t *p, const GexInputBindings &bindings) {
    for (const auto &action : bindings.pad)
        for (auto slot : action) {
            write_u32(p, slot);
            p += 4;
        }
    write_u32(p, static_cast<std::uint32_t>(bindings.pad_deadzone));
    write_u32(p + 4, static_cast<std::uint32_t>(bindings.pad_stick_as_dpad));
    write_u32(p + 8, static_cast<std::uint32_t>(bindings.pad_trigger_threshold));
    return p + 12;
}

void clamp_settings(GexSettings &s) {
    if (s.output_mode < GEX_OUTPUT_EXCLUSIVE_FULLSCREEN || s.output_mode > GEX_OUTPUT_WINDOWED)
        s.output_mode = GEX_OUTPUT_FULLSCREEN_WINDOW;
#ifdef __DREAMCAST__
    if (s.aspect_ratio < GEX_ASPECT_ORIGINAL || s.aspect_ratio > GEX_ASPECT_16_9)
        s.aspect_ratio = GEX_ASPECT_ORIGINAL;
#else
    if (s.aspect_ratio < GEX_ASPECT_ORIGINAL || s.aspect_ratio > GEX_ASPECT_DISPLAY)
        s.aspect_ratio = GEX_ASPECT_DISPLAY;
#endif
    if (s.scaling_filter < GEX_SCALING_NEAREST || s.scaling_filter > GEX_SCALING_SHARP_BILINEAR)
        s.scaling_filter = GEX_SCALING_NEAREST;
    s.framerate_60 = s.framerate_60 ? 1 : 0;
    s.vsync = s.vsync ? 1 : 0;
    s.master_volume = std::clamp(s.master_volume, 0, 100);
    s.music_volume = std::clamp(s.music_volume, 0, 100);
    s.sfx_volume = std::clamp(s.sfx_volume, 0, 100);
    s.company_logos = s.company_logos ? 1 : 0;
    s.intro = s.intro ? 1 : 0;
    s.hints_in_levels = s.hints_in_levels ? 1 : 0;
    s.hints_on_level_map = s.hints_on_level_map ? 1 : 0;
    if (s.touch_dpad_style < GEX_TOUCH_PAD_DPAD || s.touch_dpad_style > GEX_TOUCH_PAD_STICK)
        s.touch_dpad_style = GEX_TOUCH_PAD_DPAD;
    s.touch_opacity = std::clamp(s.touch_opacity, 10, 100);
    s.touch_scale = std::clamp(s.touch_scale, 70, 130);
    if (s.touch_haptics < GEX_TOUCH_HAPTICS_OFF || s.touch_haptics > GEX_TOUCH_HAPTICS_BOTH)
        s.touch_haptics = GEX_TOUCH_HAPTICS_PRESS;
    s.avoid_notch = s.avoid_notch ? 1 : 0;
    s.windowed_scale = std::clamp(s.windowed_scale, 1, 16);
    s.upscale_filter = gex_normalize_upscale_filter(s.upscale_filter);
    if (s.image_fit < GEX_IMAGE_FIT_FIT || s.image_fit > GEX_IMAGE_FIT_INTEGER)
        s.image_fit = GEX_IMAGE_FIT_FIT;
    s.deband = s.deband ? 1 : 0;
    s.pause_on_controller_disconnect = s.pause_on_controller_disconnect ? 1 : 0;
    s.performance_overlay = s.performance_overlay ? 1 : 0;
    s.dreamcast_refresh_hz = s.dreamcast_refresh_hz == 50 ? 50 : 60;
    if (s.renderer_api < static_cast<int>(gex::GraphicsApi::automatic) ||
        s.renderer_api > static_cast<int>(gex::GraphicsApi::direct3d12))
        s.renderer_api = default_renderer_api();
    gex_input_bindings_clamp(&s.bindings);
    for (auto &profile : s.controller_profiles)
        gex_input_bindings_clamp(&profile);
}

void set_defaults(GexSettings &s) {
    s.output_mode = GEX_OUTPUT_FULLSCREEN_WINDOW;
    s.aspect_ratio = default_aspect_ratio();
    s.scaling_filter = GEX_SCALING_NEAREST;
    s.framerate_60 = 1;
    s.vsync = 1;
    s.master_volume = 100;
    s.music_volume = 100;
    s.sfx_volume = 100;
    s.company_logos = 1;
    s.intro = 1;
    s.hints_in_levels = 1;
    s.hints_on_level_map = 1;
    s.touch_dpad_style = GEX_TOUCH_PAD_DPAD;
    s.touch_opacity = 70;
    s.touch_scale = 100;
    s.touch_haptics = GEX_TOUCH_HAPTICS_PRESS;
    s.avoid_notch = 1;
    s.windowed_scale = 3;
    s.upscale_filter = GEX_UPSCALE_NONE;
    s.image_fit = GEX_IMAGE_FIT_FIT;
    s.deband = 0;
    s.pause_on_controller_disconnect = 1;
    s.performance_overlay = 0;
    s.dreamcast_refresh_hz = 60;
    s.renderer_api = default_renderer_api();
    gex_input_bindings_set_defaults(&s.bindings);
    for (auto &profile : s.controller_profiles)
        profile = s.bindings;
    gex_input_bindings_set_controller_preset(&s.controller_profiles[GEX_CONTROLLER_WII_NUNCHUK - 1],
                                             GEX_CONTROLLER_WII_NUNCHUK, GEX_PAD_PRESET_DEFAULT);
}

bool deserialize_settings(const std::uint8_t *buf, std::size_t len, GexSettings &out) {
    if (!buf || len < kSettingsFileSizeV1)
        return false;
    if (buf[0] != 'G' || buf[1] != 'E' || buf[2] != 'X' || buf[3] != 'O')
        return false;
    set_defaults(out);
    const std::uint32_t version = read_u32(buf + 4);
    if (version == kSettingsVersionV1) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV1 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV1 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = default_aspect_ratio();
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.vsync = 1;
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV2 && len >= kSettingsFileSizeV2) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV2 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV2 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = 1;
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV3 && len >= kSettingsFileSizeV3) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV3 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV3 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 44)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV4 && len >= kSettingsFileSizeV4) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV4 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV4 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 44)));
        // p + 48 was legacy touch_controls mode (removed; always auto-hide on external input / non-touch).
        out.touch_dpad_style = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 52)));
        out.touch_opacity = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 56)));
        out.touch_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 60)));
        out.touch_haptics = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 64)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV5 && len >= kSettingsFileSizeV5) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV5 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV5 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 44)));
        // p + 48 reserved (former touch_controls mode).
        out.touch_dpad_style = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 52)));
        out.touch_opacity = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 56)));
        out.touch_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 60)));
        out.touch_haptics = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 64)));
        out.avoid_notch = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 68)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV6 && len >= kSettingsFileSizeV6) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV6 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV6 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 44)));
        // p + 48 reserved (former touch_controls mode).
        out.touch_dpad_style = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 52)));
        out.touch_opacity = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 56)));
        out.touch_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 60)));
        out.touch_haptics = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 64)));
        out.avoid_notch = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 68)));
        out.windowed_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 72)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV7 && len >= kSettingsFileSizeV7) {
        const std::uint32_t expected_crc = read_u32(buf + kSettingsFileSizeV7 - 4);
        if (fnv1a_32(buf, kSettingsFileSizeV7 - 4) != expected_crc)
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 44)));
        // p + 48 reserved (former touch_controls mode).
        out.touch_dpad_style = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 52)));
        out.touch_opacity = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 56)));
        out.touch_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 60)));
        out.touch_haptics = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 64)));
        out.avoid_notch = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 68)));
        out.windowed_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 72)));
        out.upscale_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 76)));
        out.image_fit = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 80)));
        clamp_settings(out);
        return true;
    }
    if (version == kSettingsVersionV8 || version == kSettingsVersionV9 || version == kSettingsVersionV10 ||
        version == kSettingsVersionV11 || version == kSettingsVersionV12 || version == kSettingsVersionV13 ||
        version == kSettingsVersionV14 || version == kSettingsVersionV15) {
        const auto size = version >= kSettingsVersionV15   ? kSettingsFileSizeV15
                          : version >= kSettingsVersionV14 ? kSettingsFileSizeV14
                          : version >= kSettingsVersionV12 ? kSettingsFileSizeV12
                          : version == kSettingsVersionV11
                              ? kSettingsFileSizeV11
                              : (version == kSettingsVersionV10
                                     ? kSettingsFileSizeV10
                                     : (version == kSettingsVersionV9 ? kSettingsFileSizeV9 : kSettingsFileSizeV8));
        if (len < size || fnv1a_32(buf, size - 4) != read_u32(buf + size - 4))
            return false;
        const std::uint8_t *p = buf + 8;
        out.output_mode = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 0)));
        out.aspect_ratio = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 4)));
        out.scaling_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 8)));
        out.framerate_60 = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 12)));
        out.vsync = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 16)));
        out.master_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 20)));
        out.music_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 24)));
        out.sfx_volume = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 28)));
        out.company_logos = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 32)));
        out.intro = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 36)));
        out.hints_in_levels = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 40)));
        out.hints_on_level_map = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 44)));
        // p + 48 reserved (former touch_controls mode).
        out.touch_dpad_style = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 52)));
        out.touch_opacity = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 56)));
        out.touch_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 60)));
        out.touch_haptics = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 64)));
        out.avoid_notch = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 68)));
        out.windowed_scale = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 72)));
        out.upscale_filter = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 76)));
        out.image_fit = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 80)));
        out.deband = static_cast<int>(static_cast<std::int32_t>(read_u32(p + 84)));
        if (version >= kSettingsVersionV9)
            out.pause_on_controller_disconnect = read_u32(p + 88) != 0;
        if (version >= kSettingsVersionV10)
            out.performance_overlay = read_u32(p + 92) != 0;
        if (version >= kSettingsVersionV11) {
            // V11 writers zeroed this word; earlier formats may contain a touch setting.
            out.dreamcast_refresh_hz = read_u32(p + 48) == 50u ? 50 : 60;
            const std::uint8_t *bp = p + 96;
            for (int a = 0; a < GEX_BIND_ACTION_COUNT; ++a) {
                for (int s = 0; s < GEX_BIND_MAX_SLOTS; ++s) {
                    out.bindings.kb[a][s] = read_u16(bp);
                    bp += 2;
                }
            }
            bp = read_controller_bindings(bp, out.bindings, version >= kSettingsVersionV14);
            if (version >= kSettingsVersionV12)
                for (auto &profile : out.controller_profiles)
                    bp = read_controller_bindings(bp, profile, version >= kSettingsVersionV14);
            if (version >= kSettingsVersionV15)
                out.renderer_api = static_cast<std::int32_t>(read_u32(bp));
        }
        clamp_settings(out);
        return true;
    }
    return false;
}

void serialize_settings(const GexSettings &s, std::uint8_t *buf) {
    buf[0] = 'G';
    buf[1] = 'E';
    buf[2] = 'X';
    buf[3] = 'O';
    write_u32(buf + 4, kSettingsVersionV15);
    std::uint8_t *p = buf + 8;
    write_u32(p + 0, static_cast<std::uint32_t>(s.output_mode));
    write_u32(p + 4, static_cast<std::uint32_t>(s.aspect_ratio));
    write_u32(p + 8, static_cast<std::uint32_t>(s.scaling_filter));
    write_u32(p + 12, static_cast<std::uint32_t>(s.framerate_60));
    write_u32(p + 16, static_cast<std::uint32_t>(s.vsync));
    write_u32(p + 20, static_cast<std::uint32_t>(s.master_volume));
    write_u32(p + 24, static_cast<std::uint32_t>(s.music_volume));
    write_u32(p + 28, static_cast<std::uint32_t>(s.sfx_volume));
    write_u32(p + 32, static_cast<std::uint32_t>(s.company_logos));
    write_u32(p + 36, static_cast<std::uint32_t>(s.intro));
    write_u32(p + 40, static_cast<std::uint32_t>(s.hints_in_levels));
    write_u32(p + 44, static_cast<std::uint32_t>(s.hints_on_level_map));
    write_u32(p + 48, s.dreamcast_refresh_hz == 50 ? 50u : 0u);
    write_u32(p + 52, static_cast<std::uint32_t>(s.touch_dpad_style));
    write_u32(p + 56, static_cast<std::uint32_t>(s.touch_opacity));
    write_u32(p + 60, static_cast<std::uint32_t>(s.touch_scale));
    write_u32(p + 64, static_cast<std::uint32_t>(s.touch_haptics));
    write_u32(p + 68, static_cast<std::uint32_t>(s.avoid_notch));
    write_u32(p + 72, static_cast<std::uint32_t>(s.windowed_scale));
    write_u32(p + 76, static_cast<std::uint32_t>(s.upscale_filter));
    write_u32(p + 80, static_cast<std::uint32_t>(s.image_fit));
    write_u32(p + 84, static_cast<std::uint32_t>(s.deband));
    write_u32(p + 88, static_cast<std::uint32_t>(s.pause_on_controller_disconnect));
    write_u32(p + 92, static_cast<std::uint32_t>(s.performance_overlay));
    std::uint8_t *bp = p + 96;
    for (int a = 0; a < GEX_BIND_ACTION_COUNT; ++a) {
        for (int slot = 0; slot < GEX_BIND_MAX_SLOTS; ++slot) {
            write_u16(bp, s.bindings.kb[a][slot]);
            bp += 2;
        }
    }
    bp = write_controller_bindings(bp, s.bindings);
    for (const auto &profile : s.controller_profiles)
        bp = write_controller_bindings(bp, profile);
    write_u32(bp, static_cast<std::uint32_t>(s.renderer_api));
    write_u32(buf + kSettingsFileSizeV15 - 4, fnv1a_32(buf, kSettingsFileSizeV15 - 4));
}

} // namespace

extern "C" {

void SetMusicVolume(int volumeSetting, int applyImmediately);
void SetSoundEffectVolume(int volume, int applyNow);
void SetVoiceVolume(int volumeSetting, int applyImmediately);

void gex_settings_init(void) {
    if (g_settings_initialized)
        return;
    g_settings_initialized = true;
    (void)gex_settings_reload();
}

int gex_settings_reload(void) {
    g_settings_initialized = true;
    set_defaults(g_settings);

    int loaded_from_storage = 0;
    std::uint8_t raw[kSettingsFileSizeV15]{};
    std::size_t got = 0;
    if (gex_platform_settings_read(raw, sizeof(raw), &got)) {
        GexSettings loaded{};
        if (deserialize_settings(raw, got, loaded)) {
            g_settings = loaded;
            if (read_u32(raw + 4) < kSettingsVersionV12)
                for (auto &profile : g_settings.controller_profiles)
                    profile = g_settings.bindings;
            auto &nunchuk = g_settings.controller_profiles[GEX_CONTROLLER_WII_NUNCHUK - 1];
            if (read_u32(raw + 4) < kSettingsVersionV13 &&
                gex_input_bindings_detect_pad_preset(&nunchuk) == GEX_PAD_PRESET_DEFAULT)
                gex_input_bindings_set_controller_preset(&nunchuk, GEX_CONTROLLER_WII_NUNCHUK, GEX_PAD_PRESET_DEFAULT);
            if (read_u32(raw + 4) < kSettingsVersionV14) {
                for (int preset = 0; preset < GEX_PAD_PRESET_COUNT; ++preset) {
                    GexInputBindings current{};
                    gex_input_bindings_set_controller_preset(&current, GEX_CONTROLLER_WII_NUNCHUK, preset);
                    auto legacy = current;
                    for (auto &action : legacy.pad)
                        for (auto &slot : action)
                            if (slot >= GEX_PAD_STICK_UP)
                                slot = 0;
                    if (std::memcmp(nunchuk.pad, legacy.pad, sizeof(legacy.pad)) == 0) {
                        std::memcpy(nunchuk.pad, current.pad, sizeof(current.pad));
                        break;
                    }
                }
            }
            loaded_from_storage = 1;
        }
    }

    if (const char *fps_env = std::getenv("GEX_FPS"); fps_env && fps_env[0] != '\0') {
        if (std::strcmp(fps_env, "30") == 0)
            g_settings.framerate_60 = 0;
        else if (std::strcmp(fps_env, "60") == 0)
            g_settings.framerate_60 = 1;
    }
    clamp_settings(g_settings);
    return loaded_from_storage;
}

#ifdef GEX_ENABLE_TOUCH_CONTROLS
void gex_touch_apply_settings(int dpad_style, int opacity, int scale, int haptics);
#endif
#ifdef __ANDROID__
void gex_android_apply_avoid_notch(int enabled);
#endif

void gex_settings_apply_controls(void) {
    clamp_settings(g_settings);
#ifdef GEX_ENABLE_TOUCH_CONTROLS
    gex_touch_apply_settings(g_settings.touch_dpad_style, g_settings.touch_opacity, g_settings.touch_scale,
                             g_settings.touch_haptics);
#endif
}

void gex_settings_apply_video(void) {
    clamp_settings(g_settings);
#ifdef __DREAMCAST__
    static bool s_dc_video_initialized = false;
    if (!s_dc_video_initialized) {
        s_dc_video_initialized = true;
        gex_renderer_set_viewport_width(g_settings.aspect_ratio == GEX_ASPECT_16_9 ? 398 : 320);
    }
#else
    gex_video_apply_settings(g_settings.output_mode, g_settings.aspect_ratio, g_settings.scaling_filter,
                             g_settings.vsync, g_settings.windowed_scale, g_settings.upscale_filter,
                             g_settings.image_fit, g_settings.deband);
#ifdef __ANDROID__
    gex_android_apply_avoid_notch(g_settings.avoid_notch);
#endif
#endif
}

void gex_settings_apply_audio(void) {
    clamp_settings(g_settings);
    audio_set_master_volume(g_settings.master_volume);

    gAudioMusicPlaybackEnabled = 1;
    gAudioSoundEffectsPlaybackEnabled = 1;
    gAudioVoiceEffectsPlaybackEnabled = 1;
    gLevelLoadedObjectListEnd = 1;
    gMenuMainStateFlag = 1;
    gLevelObjectListEnd = 1;

    SetMusicVolume(g_settings.music_volume, 0);
    SetSoundEffectVolume(g_settings.sfx_volume, 0);
    SetVoiceVolume(g_settings.sfx_volume, 0);
}

void gex_settings_apply_all(void) {
    gex_settings_apply_video();
    gex_settings_apply_audio();
    gex_settings_apply_controls();
}

int gex_settings_save(void) {
    clamp_settings(g_settings);
    std::uint8_t raw[kSettingsFileSizeV15]{};
    serialize_settings(g_settings, raw);
    return gex_platform_settings_write(raw, sizeof(raw));
}

const GexSettings *gex_settings_get(void) {
    if (!g_settings_initialized)
        gex_settings_init();
    return &g_settings;
}

GexSettings *gex_settings_mut(void) {
    if (!g_settings_initialized)
        gex_settings_init();
    return &g_settings;
}

GexInputBindings *gex_settings_controller_bindings_mut(int profile) {
    auto *settings = gex_settings_mut();
    return profile > GEX_CONTROLLER_SHARED && profile < GEX_CONTROLLER_PROFILE_COUNT
               ? &settings->controller_profiles[profile - 1]
               : &settings->bindings;
}

const GexInputBindings *gex_settings_controller_bindings(int profile) {
    return gex_settings_controller_bindings_mut(profile);
}

int gex_settings_framerate_60(void) {
    return gex_settings_get()->framerate_60;
}

int gex_settings_perf_overlay_enabled(void) {
    return gex_settings_get()->performance_overlay;
}

int gex_settings_company_logos_enabled(void) {
    return gex_settings_get()->company_logos;
}

int gex_settings_intro_enabled(void) {
    return gex_settings_get()->intro;
}

int gex_settings_hints_in_levels(void) {
    return gex_settings_get()->hints_in_levels;
}

int gex_settings_hints_on_level_map(void) {
    return gex_settings_get()->hints_on_level_map;
}

} // extern "C"
