#pragma once

#include "gex/game/input_bindings.h"
#include "gex/platform/graphics_api.h"

#include <cstddef>
#include <cstdint>

enum GexOutputMode : int {
    GEX_OUTPUT_EXCLUSIVE_FULLSCREEN = 0,
    GEX_OUTPUT_FULLSCREEN_WINDOW = 1,
    GEX_OUTPUT_WINDOWED = 2,
};

enum GexAspectRatio : int {
    GEX_ASPECT_ORIGINAL = 0,
    GEX_ASPECT_16_9 = 1,
    GEX_ASPECT_DISPLAY = 2,
};

enum GexScalingFilter : int {
    GEX_SCALING_NEAREST = 0,
    GEX_SCALING_BILINEAR = 1,
    GEX_SCALING_SHARP_BILINEAR = 2,
};

enum GexUpscaleFilter : int {
    GEX_UPSCALE_NONE = 0,
    GEX_UPSCALE_XBRZ = 1,
    // Values 2 through 4 are retired; keep the persisted ID for Scale2x.
    GEX_UPSCALE_SCALE2X = 5,
};

constexpr GexUpscaleFilter gex_normalize_upscale_filter(int filter) {
    switch (filter) {
    case GEX_UPSCALE_XBRZ:
        return GEX_UPSCALE_XBRZ;
    case GEX_UPSCALE_SCALE2X:
        return GEX_UPSCALE_SCALE2X;
    default:
        return GEX_UPSCALE_NONE;
    }
}

enum GexImageFit : int {
    GEX_IMAGE_FIT_FIT = 0,
    GEX_IMAGE_FIT_CROP = 1,
    GEX_IMAGE_FIT_INTEGER = 2,
};

enum GexTouchPadStyle : int {
    GEX_TOUCH_PAD_DPAD = 0,
    GEX_TOUCH_PAD_STICK = 1,
};

enum GexTouchHaptics : int {
    GEX_TOUCH_HAPTICS_OFF = 0,
    GEX_TOUCH_HAPTICS_PRESS = 1,
    GEX_TOUCH_HAPTICS_BOTH = 2,
};

struct GexSettings {
    int output_mode;        // GexOutputMode (PC only)
    int aspect_ratio;       // GexAspectRatio (PC/Android: Original/16:9/Display, DC: Original/16:9)
    int scaling_filter;     // GexScalingFilter (PC/Android)
    int framerate_60;       // 0 = 30 FPS, 1 = 60 FPS
    int vsync;              // 0 = Off, 1 = On (PC only)
    int master_volume;      // 0..100
    int music_volume;       // 0..100
    int sfx_volume;         // 0..100
    int company_logos;      // 0 = Off, 1 = On (GEX000.AVI)
    int intro;              // 0 = Off, 1 = On (GEX001.AVI + GEX002.AVI)
    int hints_in_levels;    // 0 = Off, 1 = On (level '?' hint objects)
    int hints_on_level_map; // 0 = Off, 1 = On (map tutorial popups)
    int touch_dpad_style;   // GexTouchPadStyle (Android only)
    int touch_opacity;      // 10..100 in steps of 10 (Android only)
    int touch_scale;        // 70..130 in steps of 10 (Android only)
    int touch_haptics;      // GexTouchHaptics (Android only)
    int avoid_notch;        // 0 = Off, 1 = On (Android only)
    int windowed_scale;     // 1..16 (Desktop only)
    int upscale_filter;     // GexUpscaleFilter (non-DC)
    int image_fit;          // GexImageFit (non-DC)
    int deband;             // 0 = Off, 1 = On (non-DC; edge-stopping deband before upscaling)
    int pause_on_controller_disconnect; // 0 = Off, 1 = On
    int performance_overlay; // 0 = Off, 1 = On
    GexInputBindings bindings;
    int dreamcast_refresh_hz; // 60 or 50 (Dreamcast only)
    GexInputBindings controller_profiles[GEX_CONTROLLER_PROFILE_COUNT - 1];
    int renderer_api; // GraphicsApi; changes take effect on the next launch.
};

inline constexpr std::size_t GEX_SETTINGS_FILE_SIZE = 1240;

extern "C" {
void gex_settings_init(void);
void gex_settings_apply_all(void);
int gex_settings_reload(void);
void gex_settings_apply_video(void);
void gex_settings_apply_audio(void);
void gex_settings_apply_controls(void);
int gex_settings_save(void);
const GexSettings *gex_settings_get(void);
GexSettings *gex_settings_mut(void);
const GexInputBindings *gex_settings_controller_bindings(int profile);
GexInputBindings *gex_settings_controller_bindings_mut(int profile);

int gex_settings_framerate_60(void);
int gex_settings_perf_overlay_enabled(void);
int gex_settings_company_logos_enabled(void);
int gex_settings_intro_enabled(void);
int gex_settings_hints_in_levels(void);
int gex_settings_hints_on_level_map(void);

int gex_platform_settings_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes);
int gex_platform_settings_write(const void *buffer, std::size_t bytes);
int gex_platform_touch_layout_read(void *buffer, std::size_t max_bytes, std::size_t *out_bytes);
int gex_platform_touch_layout_write(const void *buffer, std::size_t bytes);
}
