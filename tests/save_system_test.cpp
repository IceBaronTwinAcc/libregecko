#include "gex/engine/perf_overlay.h"
#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "gex/platform/pixel_scaler.h"

#undef NDEBUG
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>

extern "C" {
extern int gCurrentLevelIndex;
extern int gCurrentLevelId;
extern int gLevelLoadedLevelIndex;
extern int gLevelM1PlayLevelStateFlag, gLevelM1PlayLevelStateFlagSlot3;
extern GXObject *gPlayerObject;
extern gex::LevelState *gBlockAnims;
extern volatile int gLevelTileDrawingEnabled;
extern unsigned char gLevelRemoteCollectionFlags[0x90];
extern unsigned char gLevelRemoteDiscoveryFlags[0x90];
extern unsigned char gRemotesGained[0x90];
extern unsigned char gLevelStartDoorFlags[0x90];
extern int gPlayerBonusRemoteCollectionMask;
extern unsigned char gBonusLevelState[7];
extern int gPlayerExtraLifeCount;
extern int gPlayerMaxHitPoints;
extern int gShowMapTutorials;
extern int gTitleScreenCheatProcessed;
extern char gRemoteObjectId[19];
}

int main() {
    const auto save_path = std::filesystem::current_path() / "test_gex_save.bin";
    std::error_code ec;
    std::filesystem::remove(save_path, ec);

#if defined(_WIN32)
    _putenv_s("GEX_SAVE_PATH", save_path.string().c_str());
#else
    setenv("GEX_SAVE_PATH", save_path.string().c_str(), 1);
#endif

    /* Seed synthetic remote IDs for unit testing (retail values are loaded from GEX.exe at runtime). */
    for (int i = 0; i < 19; ++i)
        gRemoteObjectId[i] = static_cast<char>(i + 1);

    /* Initial reload on missing file -> all 3 decks empty. */
    assert(gex_save_reload() == 0);
    for (int i = 0; i < GEX_SAVE_SLOT_COUNT; ++i) {
        GexSaveSlotSummary s{};
        assert(gex_save_get_slot_summary(i, &s) == 1);
        assert(s.occupied == 0);
        assert(s.levels_cleared == 0);
    }

    /* Populate globals and commit into Deck 1 (slot 0). */
    gTitleScreenCheatProcessed = 0;
    gCurrentLevelIndex = 0x33;
    gCurrentLevelId = 0x12;
    std::memset(gLevelRemoteCollectionFlags, 0, sizeof(gLevelRemoteCollectionFlags));
    std::memset(gLevelRemoteDiscoveryFlags, 0, sizeof(gLevelRemoteDiscoveryFlags));
    std::memset(gRemotesGained, 0, sizeof(gRemotesGained));
    std::memset(gLevelStartDoorFlags, 0, sizeof(gLevelStartDoorFlags));
    gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[0])] = 3;
    gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[1])] = 3;
    gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[2])] = 2;
    gLevelRemoteDiscoveryFlags[static_cast<unsigned char>(gRemoteObjectId[0])] = 2;
    gLevelStartDoorFlags[10] = 1;
    gPlayerBonusRemoteCollectionMask = 0x15;
    gBonusLevelState[2] = 7;
    gPlayerExtraLifeCount = 9;
    gPlayerMaxHitPoints = 5;
    gShowMapTutorials = 0;

    assert(gex_save_commit_slot(0) == 1);
    assert(gex_save_get_active_slot() == 0);

    /* Reload from disk and verify Deck 1 summary + full field restore. */
    assert(gex_save_reload() == 1);
    GexSaveSlotSummary s0{};
    assert(gex_save_get_slot_summary(0, &s0) == 1);
    assert(s0.occupied == 1);
    assert(s0.levels_cleared == 3);
    assert(s0.extra_lives == 9);
    assert(s0.max_hit_points == 5);

    /* Clobber globals, then restore Deck 1. */
    gCurrentLevelIndex = 0;
    gPlayerExtraLifeCount = 1;
    gPlayerMaxHitPoints = 1;
    gPlayerBonusRemoteCollectionMask = 0;
    std::memset(gLevelRemoteCollectionFlags, 0, sizeof(gLevelRemoteCollectionFlags));

    assert(gex_save_load_slot(0) == 1);
    assert(gCurrentLevelIndex == 0x33);
    assert(gCurrentLevelId == 0x12);
    assert(gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[0])] == 3);
    assert(gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[2])] == 2);
    assert(gLevelRemoteDiscoveryFlags[static_cast<unsigned char>(gRemoteObjectId[0])] == 2);
    assert(gLevelStartDoorFlags[10] == 1);
    assert(gPlayerBonusRemoteCollectionMask == 0x15);
    assert(gBonusLevelState[2] == 7);
    assert(gPlayerExtraLifeCount == 9);
    assert(gPlayerMaxHitPoints == 5);
    assert(gShowMapTutorials == 0);

    /* Copy Deck 1 -> Deck 2 and erase Deck 1. */
    assert(gex_save_copy_slot(0, 1) == 1);
    assert(gex_save_erase_slot(0) == 1);
    assert(gex_save_reload() == 1);

    GexSaveSlotSummary s1{};
    assert(gex_save_get_slot_summary(0, &s0) == 1 && s0.occupied == 0);
    assert(gex_save_get_slot_summary(1, &s1) == 1 && s1.occupied == 1 && s1.levels_cleared == 3);

    /* Password mode (active_slot == -1) must NOT overwrite any deck on commit_active. */
    gex_save_set_active_slot(-1);
    assert(gex_save_commit_active() == 0);

    /* Corrupt one byte in the save file and verify CRC rejects it cleanly. */
    {
        std::FILE *fp = std::fopen(save_path.string().c_str(), "r+b");
        assert(fp != nullptr);
        std::fseek(fp, 32, SEEK_SET);
        int b = std::fgetc(fp);
        std::fseek(fp, 32, SEEK_SET);
        std::fputc(b ^ 0xFF, fp);
        std::fclose(fp);
    }
    assert(gex_save_reload() == 0);
    assert(gex_save_get_slot_summary(1, &s1) == 1 && s1.occupied == 0);

    std::filesystem::remove(save_path, ec);

    /* Settings save/reload round-trip via GEX_SETTINGS_PATH. */
    const auto settings_path = std::filesystem::current_path() / "test_gex_settings.bin";
    std::filesystem::remove(settings_path, ec);
#if defined(_WIN32)
    _putenv_s("GEX_SETTINGS_PATH", settings_path.string().c_str());
#else
    setenv("GEX_SETTINGS_PATH", settings_path.string().c_str(), 1);
#endif

    assert(gex_settings_reload() == 0);
    GexSettings *opt = gex_settings_mut();
    const int default_api = opt->renderer_api;
    assert(opt->pause_on_controller_disconnect == 1);
    assert(opt->performance_overlay == 0);
    assert(opt->avoid_notch == 1);
    assert(opt->windowed_scale == 3);
    assert(opt->upscale_filter == GEX_UPSCALE_NONE);
    assert(opt->image_fit == GEX_IMAGE_FIT_FIT);
    opt->output_mode = GEX_OUTPUT_WINDOWED;
    opt->windowed_scale = 6;
    opt->aspect_ratio = GEX_ASPECT_16_9;
    opt->scaling_filter = GEX_SCALING_SHARP_BILINEAR;
    opt->upscale_filter = GEX_UPSCALE_XBRZ;
    opt->image_fit = GEX_IMAGE_FIT_INTEGER;
    opt->framerate_60 = 0;
    opt->vsync = 0;
    opt->master_volume = 70;
    opt->music_volume = 40;
    opt->sfx_volume = 80;
    opt->company_logos = 0;
    opt->intro = 0;
    opt->hints_in_levels = 0;
    opt->hints_on_level_map = 0;
    opt->pause_on_controller_disconnect = 0;
    opt->performance_overlay = 1;
    opt->avoid_notch = 0;
    opt->dreamcast_refresh_hz = 50;
    opt->renderer_api = static_cast<int>(gex::GraphicsApi::vulkan);
    assert(gex_settings_save() == 1);

    /* Clobber in-memory settings, reload from disk, and verify all fields. */
    opt->output_mode = GEX_OUTPUT_EXCLUSIVE_FULLSCREEN;
    opt->windowed_scale = 1;
    opt->aspect_ratio = GEX_ASPECT_ORIGINAL;
    opt->scaling_filter = GEX_SCALING_NEAREST;
    opt->upscale_filter = GEX_UPSCALE_NONE;
    opt->image_fit = GEX_IMAGE_FIT_FIT;
    opt->framerate_60 = 1;
    opt->vsync = 1;
    opt->master_volume = 100;
    opt->music_volume = 100;
    opt->sfx_volume = 100;
    opt->company_logos = 1;
    opt->intro = 1;
    opt->hints_in_levels = 1;
    opt->hints_on_level_map = 1;
    opt->pause_on_controller_disconnect = 1;
    opt->performance_overlay = 0;
    opt->avoid_notch = 1;
    opt->dreamcast_refresh_hz = 60;
    opt->renderer_api = static_cast<int>(gex::GraphicsApi::software);

    assert(gex_settings_reload() == 1);
    const GexSettings *reloaded = gex_settings_get();
    assert(reloaded->output_mode == GEX_OUTPUT_WINDOWED);
    assert(reloaded->windowed_scale == 6);
    assert(reloaded->aspect_ratio == GEX_ASPECT_16_9);
    assert(reloaded->scaling_filter == GEX_SCALING_SHARP_BILINEAR);
    assert(reloaded->upscale_filter == GEX_UPSCALE_XBRZ);
    assert(reloaded->image_fit == GEX_IMAGE_FIT_INTEGER);
    assert(reloaded->framerate_60 == 0);
    assert(reloaded->vsync == 0);
    assert(reloaded->master_volume == 70);
    assert(reloaded->music_volume == 40);
    assert(reloaded->sfx_volume == 80);
    assert(reloaded->company_logos == 0);
    assert(reloaded->intro == 0);
    assert(reloaded->hints_in_levels == 0);
    assert(reloaded->hints_on_level_map == 0);
    assert(reloaded->pause_on_controller_disconnect == 0);
    assert(reloaded->performance_overlay == 1);
    assert(reloaded->avoid_notch == 0);
    assert(reloaded->dreamcast_refresh_hz == 50);
    assert(reloaded->renderer_api == static_cast<int>(gex::GraphicsApi::vulkan));

    // Load checksum-valid settings with retired Super-xBR, 2xSaI, and MMPX IDs.
    constexpr int kRetiredFilters[] = {2, 3, 4};
    std::uint8_t raw[GEX_SETTINGS_FILE_SIZE]{};
    std::size_t bytes = 0;
    assert(gex_platform_settings_read(raw, sizeof(raw), &bytes) == 1 && bytes == sizeof(raw));
    constexpr std::size_t kFilterOffset = 8 + 76;
    assert(raw[kFilterOffset] == 1); // Historical xBRZ ID.
    const auto set_checksum = [&](std::size_t offset) {
        std::uint32_t checksum = 2166136261u;
        for (std::size_t i = 0; i < offset; ++i)
            checksum = (checksum ^ raw[i]) * 16777619u;
        for (std::size_t i = 0; i < 4; ++i)
            raw[offset + i] = static_cast<std::uint8_t>(checksum >> (8 * i));
    };
    const auto modern_settings = std::vector<std::uint8_t>(std::begin(raw), std::end(raw));
    raw[4] = 14;
    set_checksum(sizeof(raw) - 8);
    assert(gex_platform_settings_write(raw, sizeof(raw) - 4) == 1);
    assert(gex_settings_reload() == 1);
    assert(reloaded->renderer_api == default_api);
    assert(reloaded->dreamcast_refresh_hz == 50 && reloaded->music_volume == 40);
    std::copy(modern_settings.begin(), modern_settings.end(), raw);
    assert(gex_platform_settings_write(raw, sizeof(raw)) == 1);
    assert(gex_settings_reload() == 1);
    assert(reloaded->renderer_api == static_cast<int>(gex::GraphicsApi::vulkan));
    opt->renderer_api = static_cast<int>(gex::GraphicsApi::software);
    assert(gex_settings_save() == 1 && gex_settings_reload() == 1);
    assert(reloaded->renderer_api == static_cast<int>(gex::GraphicsApi::software));
    opt->renderer_api = 999;
    assert(gex_settings_save() == 1 && gex_settings_reload() == 1);
    assert(reloaded->renderer_api == default_api);
    std::copy(modern_settings.begin(), modern_settings.end(), raw);
    for (const auto filter : kRetiredFilters) {
        raw[kFilterOffset] = static_cast<std::uint8_t>(filter);
        set_checksum(sizeof(raw) - 4);
        assert(gex_platform_settings_write(raw, sizeof(raw)) == 1);
        assert(gex_settings_reload() == 1);
        assert(reloaded->upscale_filter == GEX_UPSCALE_NONE);
        assert(reloaded->image_fit == GEX_IMAGE_FIT_INTEGER);
    }

    opt->upscale_filter = GEX_UPSCALE_SCALE2X;
    opt->bindings.kb[GEX_BIND_JUMP][0] = 'K';
    opt->bindings.pad[GEX_BIND_JUMP][0] = GEX_PAD_NORTH;
    opt->bindings.pad_deadzone = 45;
    opt->bindings.pad_stick_as_dpad = 0;
    opt->bindings.pad_trigger_threshold = 55;
    for (int profile = 1; profile < GEX_CONTROLLER_PROFILE_COUNT; ++profile) {
        auto *bindings = gex_settings_controller_bindings_mut(profile);
        bindings->pad[GEX_BIND_JUMP][0] = GEX_PAD_WEST << (profile - 1);
        bindings->pad_deadzone = 30 + profile * 5;
        bindings->pad_stick_as_dpad = profile & 1;
        bindings->pad_trigger_threshold = 35 + profile * 5;
    }
    opt->controller_profiles[0].pad[GEX_BIND_LASH][0] = GEX_PAD_STICK_UP;
    assert(gex_settings_save() == 1);
    assert(gex_platform_settings_read(raw, sizeof(raw), &bytes) == 1 && bytes == sizeof(raw));
    assert(raw[kFilterOffset] == 5); // Historical Scale2x ID.
    opt->upscale_filter = GEX_UPSCALE_NONE;
    gex_input_bindings_set_defaults(&opt->bindings);
    for (auto &profile : opt->controller_profiles)
        gex_input_bindings_set_defaults(&profile);
    assert(gex_settings_reload() == 1);
    assert(reloaded->upscale_filter == GEX_UPSCALE_SCALE2X);
    assert(reloaded->bindings.kb[GEX_BIND_JUMP][0] == 'K');
    assert(reloaded->bindings.pad[GEX_BIND_JUMP][0] == GEX_PAD_NORTH);
    assert(reloaded->bindings.pad_deadzone == 45);
    assert(reloaded->bindings.pad_stick_as_dpad == 0);
    assert(reloaded->bindings.pad_trigger_threshold == 55);
    for (int profile = 1; profile < GEX_CONTROLLER_PROFILE_COUNT; ++profile) {
        const auto *bindings = gex_settings_controller_bindings(profile);
        assert(bindings->pad[GEX_BIND_JUMP][0] == static_cast<std::uint32_t>(GEX_PAD_WEST) << (profile - 1));
        assert(bindings->pad_deadzone == 30 + profile * 5);
        assert(bindings->pad_stick_as_dpad == (profile & 1));
        assert(bindings->pad_trigger_threshold == 35 + profile * 5);
    }
    assert(reloaded->controller_profiles[0].pad[GEX_BIND_LASH][0] == GEX_PAD_STICK_UP);

    constexpr std::size_t kV12Size = 756;
    const auto downgrade_bindings = [&](unsigned version) {
        std::uint8_t modern[sizeof(raw)];
        std::memcpy(modern, raw, sizeof(raw));
        std::size_t source = 8 + 96 + GEX_BIND_ACTION_COUNT * GEX_BIND_MAX_SLOTS * 2;
        std::size_t destination = source;
        for (int profile = 0; profile < GEX_CONTROLLER_PROFILE_COUNT; ++profile) {
            for (int slot = 0; slot < GEX_BIND_ACTION_COUNT * GEX_BIND_MAX_SLOTS; ++slot) {
                raw[destination++] = modern[source];
                raw[destination++] = modern[source + 1];
                source += 4;
            }
            std::memcpy(raw + destination, modern + source, 12);
            source += 12;
            destination += 12;
        }
        assert(destination == kV12Size - 4);
        raw[4] = version;
        set_checksum(kV12Size - 4);
    };

    auto *nunchuk = gex_settings_controller_bindings_mut(GEX_CONTROLLER_WII_NUNCHUK);
    gex_input_bindings_set_pad_preset(nunchuk, GEX_PAD_PRESET_DEFAULT);
    assert(gex_settings_save() == 1);
    assert(gex_settings_reload() == 1);
    assert(gex_input_bindings_detect_pad_preset(nunchuk) == GEX_PAD_PRESET_DEFAULT);
    assert(gex_platform_settings_read(raw, sizeof(raw), &bytes) == 1);
    downgrade_bindings(12);
    assert(gex_platform_settings_write(raw, kV12Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(gex_input_bindings_detect_controller_preset(nunchuk, GEX_CONTROLLER_WII_NUNCHUK) == GEX_PAD_PRESET_DEFAULT);
    assert(nunchuk->pad_deadzone == 35 && nunchuk->pad_trigger_threshold == 40 && nunchuk->pad_stick_as_dpad == 1);
    assert(gex_settings_save() == 1);
    assert(gex_platform_settings_read(raw, sizeof(raw), &bytes) == 1);
    downgrade_bindings(13);
    assert(gex_platform_settings_write(raw, kV12Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(gex_input_bindings_detect_controller_preset(nunchuk, GEX_CONTROLLER_WII_NUNCHUK) == GEX_PAD_PRESET_DEFAULT);
    nunchuk->pad[GEX_BIND_JUMP][0] = GEX_PAD_NORTH;
    assert(gex_settings_save() == 1);
    assert(gex_platform_settings_read(raw, sizeof(raw), &bytes) == 1);
    downgrade_bindings(13);
    assert(gex_platform_settings_write(raw, kV12Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(nunchuk->pad[GEX_BIND_JUMP][0] == GEX_PAD_NORTH);

    raw[kV12Size - 5] ^= 1;
    assert(gex_platform_settings_write(raw, kV12Size) == 1);
    assert(gex_settings_reload() == 0);
    raw[kV12Size - 5] ^= 1;

    // The original V11 writer stored zero in the refresh-rate word.
    constexpr std::size_t kRefreshOffset = 8 + 48;
    constexpr std::size_t kV11Size = 360;
    raw[4] = 11;
    raw[kRefreshOffset] = 0;
    set_checksum(kV11Size - 4);
    assert(gex_platform_settings_write(raw, kV11Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(reloaded->dreamcast_refresh_hz == 60);
    for (const auto &profile : reloaded->controller_profiles)
        assert(std::memcmp(&profile, &reloaded->bindings, sizeof(profile)) == 0);

    // V10 ends before V11 input bindings; upgrading preserves defaults.
    constexpr std::size_t kV10Size = 108;
    raw[4] = 10;
    raw[kRefreshOffset] = 50;
    set_checksum(kV10Size - 4);
    assert(gex_platform_settings_write(raw, kV10Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(reloaded->bindings.kb[GEX_BIND_JUMP][0] == 'X');
    assert(reloaded->bindings.pad_deadzone == 30);
    assert(reloaded->bindings.pad_stick_as_dpad == 1);
    assert(reloaded->bindings.pad_trigger_threshold == 25);
    assert(reloaded->dreamcast_refresh_hz == 60);

    // V9 ends where V10 stores performance_overlay; upgrading defaults it to off.
    constexpr std::size_t kV9Size = 104;
    raw[4] = 9;
    set_checksum(kV9Size - 4);
    assert(gex_platform_settings_write(raw, kV9Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(reloaded->pause_on_controller_disconnect == 0);
    assert(reloaded->performance_overlay == 0);

    // V8 ends where V9 stores the disconnect-pause option. Its existing settings must still load.
    constexpr std::size_t kV8Size = 100;
    raw[4] = 8;
    set_checksum(kV8Size - 4);
    assert(gex_platform_settings_write(raw, kV8Size) == 1);
    assert(gex_settings_reload() == 1);
    assert(reloaded->pause_on_controller_disconnect == 1);
    assert(reloaded->performance_overlay == 0);
    assert(reloaded->upscale_filter == GEX_UPSCALE_SCALE2X && reloaded->image_fit == GEX_IMAGE_FIT_INTEGER);

    /* Cross-platform performance overlay sampling and software rasterizer tests. */
    {
        gex::perf_overlay_reset();
        opt->performance_overlay = 0;
        assert(gex_settings_perf_overlay_enabled() == 0);
        assert(!gex::perf_overlay_snapshot().enabled);

        std::uint16_t fb555[320 * 32];
        std::fill(std::begin(fb555), std::end(fb555), static_cast<std::uint16_t>(0x3DEFu));
        gex::perf_overlay_draw_rgb555(fb555, 320, 32, 320);
        for (std::uint16_t px : fb555)
            assert(px == 0x3DEFu);

        opt->performance_overlay = 1;
        gex::perf_overlay_sample_window(15, 250000u, 187500u, true);
        auto snap = gex::perf_overlay_snapshot();
        assert(snap.enabled);
        assert(std::strcmp(snap.line1, "60.0FPS 16.7ms 25%") == 0);
        assert(snap.line1_argb == 0xFFFFFFFFu);
        assert(snap.line2[0] == '\0');

        unsigned char map[4]{};
        gex::LevelState level{};
        level.map = map;
        GXObject player{};
        player.gob_xpos = 1234 * 65536;
        player.gob_ypos = -7 * 65536;
        gBlockAnims = &level;
        gPlayerObject = &player;
        gLevelLoadedLevelIndex = gCurrentLevelIndex;
        gLevelTileDrawingEnabled = 1;
        gLevelM1PlayLevelStateFlag = 1074 * 65536;
        gLevelM1PlayLevelStateFlagSlot3 = 19 * 65536;
        char expected[40];
        std::snprintf(expected, sizeof(expected), "L%d X1234 Y-7 CX1074 CY19", gCurrentLevelIndex);
        assert(std::strcmp(gex::perf_overlay_snapshot().line2, expected) == 0);

        gex::perf_overlay_sample_window(10, 250000u, 0u, true);
        snap = gex::perf_overlay_snapshot();
        assert(std::strcmp(snap.line1, "40.0FPS 25.0ms 100%") == 0);
        assert(snap.line1_argb == 0xFFFFFF60u);

        gex::perf_overlay_sample_window(6, 250000u, 500000u, false);
        snap = gex::perf_overlay_snapshot();
        assert(std::strcmp(snap.line1, "24.0FPS 41.7ms 0%") == 0);
        assert(snap.line1_argb == 0xFFFFFF60u);

        gex::perf_overlay_sample_window(15, 250000u, 187500u, true);
        gex::perf_overlay_draw_rgb555(fb555, 320, 32, 320);
        bool saw_pill = false;
        bool saw_glyph = false;
        for (std::uint16_t px : fb555) {
            if (px != 0x3DEFu && px != 0x7FFFu && px != 0x0000u)
                saw_pill = true;
            if (px == 0x7FFFu)
                saw_glyph = true;
        }
        assert(saw_pill && saw_glyph);

        std::uint32_t fb32[320 * 32];
        std::fill(std::begin(fb32), std::end(fb32), 0xFF808080u);
        gex::perf_overlay_draw_rgb32(fb32, 320, 32, 320);
        bool saw_pill32 = false;
        bool saw_glyph32 = false;
        for (std::uint32_t px : fb32) {
            if (px != 0xFF808080u && px != 0xFFFFFFFFu && px != 0xFF000000u)
                saw_pill32 = true;
            if (px == 0xFFFFFFFFu)
                saw_glyph32 = true;
        }
        assert(saw_pill32 && saw_glyph32);
        gLevelTileDrawingEnabled = 0;
        assert(gex::perf_overlay_snapshot().line2[0] == '\0');
        gLevelLoadedLevelIndex = -1;
        gLevelM1PlayLevelStateFlag = gLevelM1PlayLevelStateFlagSlot3 = 0;
        gBlockAnims = nullptr;
        gPlayerObject = nullptr;
        opt->performance_overlay = 0;
    }

    std::filesystem::remove(settings_path, ec);

    /* Pixel scaler & image fit tests. */
    {
        const gex::FitRect fit = gex::compute_image_fit_rect(320, 224, 1920, 1080, GEX_IMAGE_FIT_FIT);
        assert(fit.h == 1080 && fit.y == 0 && fit.w > 1540 && fit.w < 1545);

        const gex::FitRect crop = gex::compute_image_fit_rect(320, 224, 1920, 1080, GEX_IMAGE_FIT_CROP);
        assert(crop.w == 1920 && crop.x == 0 && crop.h == 1344 && crop.y == -132);

        const gex::FitRect integ = gex::compute_image_fit_rect(320, 224, 1920, 1080, GEX_IMAGE_FIT_INTEGER);
        assert(integ.w == 320 * 4 && integ.h == 224 * 4 && integ.x == (1920 - 1280) / 2 && integ.y == (1080 - 896) / 2);

        const gex::SharpPrescale pre = gex::compute_sharp_bilinear_scale(320, 224, 1543, 1080);
        assert(pre.sx == 4 && pre.sy == 4);

        /* Verify the CPU 2x upscalers preserve solid color and emit opaque ARGB. */
        constexpr int kW = 8;
        constexpr int kH = 8;
        std::vector<std::uint32_t> solid(kW * kH, 0xFF336699u);
        std::vector<std::uint32_t> out((kW * 2) * (kH * 2), 0u);
        for (const auto filter : kRetiredFilters)
            assert(!gex::upscale_2x(filter, solid.data(), kW, kH, out.data()));
        for (int filter : {GEX_UPSCALE_XBRZ, GEX_UPSCALE_SCALE2X}) {
            std::fill(out.begin(), out.end(), 0u);
            assert(gex::upscale_2x(filter, solid.data(), kW, kH, out.data()));
            for (std::uint32_t px : out)
                assert(px == 0xFF336699u);
        }

        /* Verify diagonal step produces valid opaque output with either upscaler. */
        std::vector<std::uint32_t> diag(kW * kH, 0xFF102030u);
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x)
                if (x >= y)
                    diag[static_cast<std::size_t>(y * kW + x)] = 0xFFE0C0A0u;
        for (int filter : {GEX_UPSCALE_XBRZ, GEX_UPSCALE_SCALE2X}) {
            std::fill(out.begin(), out.end(), 0u);
            assert(gex::upscale_2x(filter, diag.data(), kW, kH, out.data()));
            for (std::uint32_t px : out)
                assert((px & 0xFF000000u) == 0xFF000000u);
        }

        constexpr std::uint32_t dark = 0xFF102030u;
        constexpr std::uint32_t light = 0xFFE0C0A0u;
        const std::uint32_t corner[] = {light, light, dark, light, dark, dark, dark, dark, dark};
        std::uint32_t single[4]{};
        assert(gex::upscale_2x(GEX_UPSCALE_SCALE2X, &dark, 1, 1, single));
        for (const auto pixel : single)
            assert(pixel == dark);

        std::uint32_t scaled[36]{};
        assert(gex::upscale_2x(GEX_UPSCALE_SCALE2X, corner, 3, 3, scaled));
        for (const auto pixel : scaled)
            assert(pixel == dark || pixel == light);
        assert(scaled[14] == light && scaled[15] == dark && scaled[20] == dark && scaled[21] == dark);
    }

    {
        constexpr int w = 12, h = 10;
        std::vector<std::uint32_t> input(w * h, 0xff848484u), debanded(w * h), scaled(w * h * 4);
        input[3 * w + 4] = input[4 * w + 3] = 0xff9c9c9cu;
        input[4 * w + 2] = 0xff949494u;
        gex::deband_frame(input.data(), w, h, debanded.data(), false);
        const auto left = debanded[4 * w + 3];
        const auto center = debanded[4 * w + 4];
        assert(left != debanded[3 * w + 4] && left != input[4 * w + 3] && left != center);

        constexpr int pitch = w * 2, corner = 8 * pitch + 8;
        assert(gex::upscale_2x(GEX_UPSCALE_SCALE2X, debanded.data(), w, h, scaled.data(), false));
        assert(scaled[corner] == center);
        assert(gex::upscale_2x(GEX_UPSCALE_SCALE2X, debanded.data(), w, h, scaled.data(), false, input.data()));
        assert(scaled[corner] == left && scaled[corner + 1] == center);
        assert(scaled[corner + pitch] == center && scaled[corner + pitch + 1] == debanded[4 * w + 5]);

        const std::uint32_t edge_shape[]{0xff848484u, 0xff9c9c9cu, 0xff949494u, 0xff9c9c9cu};
        const std::uint32_t edge_colors[]{center, left, left, left};
        assert(gex::upscale_2x(GEX_UPSCALE_SCALE2X, edge_colors, 2, 2, scaled.data(), false, edge_shape));
        assert(scaled[0] == center);
    }

    // Odd-height, nonuniform frames exercise the split and its neighboring rows,
    // including across successive calls with different dimensions.
    for (const int w : {320, 398, 320}) {
        constexpr int h = 225;
        std::vector<std::uint32_t> input(w * h), serial(w * h), automatic(w * h);
        std::vector<std::uint32_t> serial2x(w * h * 4), automatic2x(w * h * 4);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                input[y * w + x] = 0xff000000u | ((x * 41u + y * 113u) & 0x3f3fu) |
                                   ((x + y) % 13 < 5 ? 0x903000u : 0x104000u);

        gex::deband_frame(input.data(), w, h, serial.data(), false);
        gex::deband_frame(input.data(), w, h, automatic.data());
        if (serial != automatic || !gex::upscale_2x(GEX_UPSCALE_XBRZ, serial.data(), w, h, serial2x.data(), false) ||
            !gex::upscale_2x(GEX_UPSCALE_XBRZ, automatic.data(), w, h, automatic2x.data(), true, input.data()) ||
            serial2x != automatic2x) {
            std::fputs("CPU postprocessing differs between serial and automatic execution\n", stderr);
            return 1;
        }
    }

    std::puts("save_system_test: OK");
    return 0;
}
