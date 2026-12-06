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
constexpr std::size_t kSettingsFileSizeV1 = 4 + 4 + 10 * 4 + 4; // 52 bytes
constexpr std::size_t kSettingsFileSizeV2 = 4 + 4 + 11 * 4 + 4; // 56 bytes
constexpr std::size_t kSettingsFileSizeV3 = 4 + 4 + 12 * 4 + 4; // 60 bytes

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
    GEX_ASPECT_ORIGINAL,          // aspect_ratio
#else
    GEX_ASPECT_DISPLAY,           // aspect_ratio
#endif
    GEX_SCALING_NEAREST,          // scaling_filter
    1,                            // framerate_60
    1,                            // vsync
    100,                          // master_volume
    100,                          // music_volume
    100,                          // sfx_volume
    1,                            // company_logos
    1,                            // intro
    1,                            // hints_in_levels
    1,                            // hints_on_level_map
};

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
    if (s.scaling_filter < GEX_SCALING_NEAREST || s.scaling_filter > GEX_SCALING_BILINEAR)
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
}

bool deserialize_settings(const std::uint8_t *buf, std::size_t len, GexSettings &out) {
    if (!buf || len < kSettingsFileSizeV1)
        return false;
    if (buf[0] != 'G' || buf[1] != 'E' || buf[2] != 'X' || buf[3] != 'O')
        return false;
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
    return false;
}

void serialize_settings(const GexSettings &s, std::uint8_t *buf) {
    buf[0] = 'G';
    buf[1] = 'E';
    buf[2] = 'X';
    buf[3] = 'O';
    write_u32(buf + 4, kSettingsVersionV3);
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
    write_u32(buf + kSettingsFileSizeV3 - 4, fnv1a_32(buf, kSettingsFileSizeV3 - 4));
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
    std::uint8_t raw[kSettingsFileSizeV3]{};
    std::size_t got = 0;
    if (gex_platform_settings_read(raw, sizeof(raw), &got)) {
        GexSettings loaded{};
        if (deserialize_settings(raw, got, loaded)) {
            g_settings = loaded;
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
                             g_settings.vsync);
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
}

int gex_settings_save(void) {
    clamp_settings(g_settings);
    std::uint8_t raw[kSettingsFileSizeV3]{};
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

int gex_settings_framerate_60(void) {
    return gex_settings_get()->framerate_60;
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
