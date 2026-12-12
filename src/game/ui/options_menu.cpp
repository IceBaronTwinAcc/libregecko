#include "gex/engine/audio_api.h"
#include "gex/engine/quarter_sine.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "menu_text.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" {

extern int gMenuHelpBoxTextOriginX;
extern int gMenuHelpBoxTextOriginY;
extern int gObjectPalWaitFadeStateFlag;
extern int gTimerCurrentFrameCount;

void MainMenuButtonDraw(GXObject *);
GXObject *GOB_FindWithWork0(int, int);
void graphics_operation_secondary(GXObject *);
void menu_advance_text_wave_phase(int);
void GFX_DrawRectHelper(int, int, int, int, unsigned int, unsigned int);
void GFX_Fade(int duration, int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax);
void TXT_DrawPrintFP(int, int, const char *, ...);
int TXT_PixelLength(char *);
#ifdef __ANDROID__
void gex_android_open_touch_editor();
#endif

} // extern "C"

namespace {

enum OptionsPage {
    kPageRoot = 0,
    kPageVideo = 1,
    kPageAudio = 2,
    kPageGameplay = 3,
#ifdef __ANDROID__
    kPageControls = 4,
#endif
};

enum FadeState {
    kFadeIdle = 0,
    kFadeInPending = 1,
    kFadeOutToPage = 2,
    kFadeOutToExit = 3,
    kFadeInSaving = 4,
    kSavingCommit = 5,
    kFadeOutAfterSave = 6,
    kFadeInMainMenu = 7,
};

constexpr int kTitleScale10 = 9;
constexpr int kRootItemScale10 = 8;
constexpr int kSubItemScale10 = 7;
constexpr int kSubLineStepFp = 14 << 16;
constexpr int kBaseAdvanceFp = 0x110000;
constexpr int kExtraGapFp = 0x20000;
constexpr int kScreenWidthFp = 320 << 16;
constexpr int kLeftMarginFp = 12 << 16;
constexpr int kRightEdgeFp = 308 << 16;

int g_options_page = kPageRoot;
int g_options_cursor = 0;
int g_root_cursor = 0;
int g_video_scroll = 0;
int g_video_scroll_y_fp = 0;
bool g_options_dirty = false;
bool g_options_from_pause = false;
FadeState g_fade_state = kFadeIdle;
int g_pending_page = kPageRoot;
int g_pending_cursor = 0;

int scaled_advance_fp(int scale10) {
    if (scale10 != 0 && scale10 != 10)
        return (scale10 * kBaseAdvanceFp) / 10;
    return kBaseAdvanceFp;
}

int measure_text_fp(const char *text, int scale10) {
    if (!text)
        return 0;
    const int adv = scaled_advance_fp(scale10);
    int total = 0;
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ' ')
            total += (adv >> 1) + kExtraGapFp;
        else if (*p == ':')
            total += ((adv * 3) / 5) + kExtraGapFp;
        else
            total += adv + kExtraGapFp;
    }
    return total;
}

int eval_wave_offset(int phase) {
    const int p = phase & 0xff;
    if (p > 0x80) {
        if (p - 0x80 > 0x40)
            return -gex::quarter_sine(256, -p);
        return -gex::quarter_sine(-128, p);
    }
    if (p <= 0x40)
        return gex::quarter_sine(0, p);
    return gex::quarter_sine(128, -p);
}

extern "C" void gex_sanitize_menu_font_glyph_3(GXObject *);

constexpr int kVideoRowStepFp = 32 << 16;
constexpr int kVideoClipFullTopFp = 56 << 16;
constexpr int kVideoClipFullBotFp = 166 << 16;
constexpr int kVideoFlattenSpanFp = 16 << 16;
constexpr int kVideoClipMinFp = kVideoClipFullTopFp - kVideoFlattenSpanFp;
constexpr int kVideoClipMaxFp = kVideoClipFullBotFp + kVideoFlattenSpanFp;

constexpr int clipped_y_scale_fp(int line_y_fp, int base_scale_fp) {
    if (line_y_fp <= kVideoClipMinFp || line_y_fp >= kVideoClipMaxFp)
        return 0;
    if (line_y_fp >= kVideoClipFullTopFp && line_y_fp <= kVideoClipFullBotFp)
        return base_scale_fp;
    const bool top = line_y_fp < kVideoClipFullTopFp;
    const std::int64_t distance = top ? line_y_fp - kVideoClipMinFp : kVideoClipMaxFp - line_y_fp;
    return static_cast<int>(base_scale_fp * distance / kVideoFlattenSpanFp);
}

int glyph_wave_y(gex::menu::TextWave wave, int x_fp, int y_fp, int glyph) {
    const auto phase = static_cast<unsigned>(x_fp) + static_cast<unsigned>(y_fp) + wave.phase;
    const int coord = static_cast<int>((phase * 0x17u) >> 16);
    return eval_wave_offset(glyph * 0xd + coord) * 3 * wave.scale20 / 20;
}

void draw_text(GXObject *gob, int x_fp, int y_fp, int scale10, gex::menu::TextWave wave, const char *text,
               bool clip_scroll = false, bool selected = false) {
    if (!text)
        return;
    if (!gob) {
        TXT_DrawPrintFP(x_fp, y_fp, selected ? "> %s" : "%s", text);
        return;
    }

    const int scaleFp = (scale10 > 0 && scale10 != 10) ? ((scale10 * 0x10000) / 10) : 0x10000;
    const int yScaleFp = clip_scroll ? clipped_y_scale_fp(y_fp, scaleFp) : scaleFp;
    if (yScaleFp <= 0)
        return;

    const int savedX = gob->gob_xpos;
    const int savedY = gob->gob_ypos;
    const int savedLastDrawX = gob->gob_lastDrawX;
    const int savedLastDrawY = gob->gob_lastDrawY;
    const int savedXScale = gob->gob_xScale;
    const int savedYScale = gob->gob_yScale;
    const int savedFrame = gob->gob_currentFrameIndex;

    const int adv = scaled_advance_fp(scale10);

    gob->gob_xScale = scaleFp;
    gob->gob_yScale = yScaleFp;
    gob->gob_xpos = x_fp;
    gob->gob_ypos = y_fp;
    gob->gob_lastDrawX = x_fp;
    gob->gob_lastDrawY = y_fp;

    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ' ') {
            const int step = (adv >> 1) + kExtraGapFp;
            gob->gob_xpos += step;
            gob->gob_lastDrawX += step;
            continue;
        }

        if (*p == '?') {
            // The title font has no visible question mark; use the HUD glyph in its place.
            TXT_DrawPrintFP(gob->gob_xpos - (3 << 16), y_fp - (6 << 16), "?");
            gob->gob_xpos += adv + kExtraGapFp;
            gob->gob_lastDrawX += adv + kExtraGapFp;
            continue;
        }

        if (*p == ':') {
            const int dotIdx = '.' - 0x20;
            const int colonAdv = (adv * 3) / 5;
            const int savedCharX = gob->gob_xpos;
            const int savedCharLastX = gob->gob_lastDrawX;
            const int centerShift = (adv - colonAdv) / 2;

            gob->gob_currentFrameIndex = dotIdx;
            gob->gob_flags2 |= 0x1000000;
            gob->gob_xpos = savedCharX + centerShift;
            gob->gob_lastDrawX = savedCharLastX + centerShift;

            int baseY = y_fp;
            if (wave.phase != 0xffffffffu)
                baseY += glyph_wave_y(wave, gob->gob_xpos, y_fp, dotIdx);

            const int lowDy = -(((2 * scale10) / 10) << 16);
            const int highDy = -(((8 * scale10) / 10) << 16);

            gob->gob_ypos = baseY + lowDy;
            gob->gob_lastDrawY = baseY + lowDy;
            graphics_operation_secondary(gob);

            gob->gob_ypos = baseY + highDy;
            gob->gob_lastDrawY = baseY + highDy;
            graphics_operation_secondary(gob);

            const int step = colonAdv + kExtraGapFp;
            gob->gob_xpos = savedCharX + step;
            gob->gob_lastDrawX = savedCharLastX + step;
            continue;
        }

        const int glyphIdx = static_cast<unsigned char>(*p) - 0x20;
        gob->gob_currentFrameIndex = glyphIdx;
        gob->gob_flags2 |= 0x1000000;
        gex_sanitize_menu_font_glyph_3(gob);

        if (wave.phase != 0xffffffffu) {
            const int dy = glyph_wave_y(wave, gob->gob_xpos, y_fp, glyphIdx);
            gob->gob_ypos = y_fp + dy;
            gob->gob_lastDrawY = y_fp + dy;
        } else {
            gob->gob_ypos = y_fp;
            gob->gob_lastDrawY = y_fp;
        }

        graphics_operation_secondary(gob);

        const int step = adv + kExtraGapFp;
        gob->gob_xpos += step;
        gob->gob_lastDrawX += step;
    }

    gob->gob_xpos = savedX;
    gob->gob_ypos = savedY;
    gob->gob_lastDrawX = savedLastDrawX;
    gob->gob_lastDrawY = savedLastDrawY;
    gob->gob_xScale = savedXScale;
    gob->gob_yScale = savedYScale;
    gob->gob_currentFrameIndex = savedFrame;
}

void draw_text(GXObject *gob, int x_fp, int y_fp, int scale10, bool selected, const char *text,
               bool clip_scroll = false) {
    const gex::menu::TextWave wave{selected ? gMenuMainTextWavePhase : 0xffffffffu, 2 * scale10};
    draw_text(gob, x_fp, y_fp, scale10, wave, text, clip_scroll, selected);
}

void draw_centered_text(GXObject *gob, int y_fp, int scale10, bool wavy, const char *text) {
    const int width = gob ? measure_text_fp(text, scale10) : TXT_PixelLength(const_cast<char *>(text));
    draw_text(gob, (kScreenWidthFp - width) / 2, y_fp, scale10, wavy, text);
}

void draw_left_text(GXObject *gob, int x_fp, int y_fp, int scale10, bool wavy, const char *text,
                    bool clip_scroll = false) {
    if (!text)
        return;
    const char *line_start = text;
    int line_y = y_fp;
    while (true) {
        const char *nl = std::strchr(line_start, '\n');
        if (!nl) {
            draw_text(gob, x_fp, line_y, scale10, wavy, line_start, clip_scroll);
            break;
        }
        char buf[64];
        const std::size_t len = static_cast<std::size_t>(nl - line_start);
        const std::size_t copy_len = (len < sizeof(buf) - 1) ? len : (sizeof(buf) - 1);
        std::memcpy(buf, line_start, copy_len);
        buf[copy_len] = '\0';
        draw_text(gob, x_fp, line_y, scale10, wavy, buf, clip_scroll);
        line_start = nl + 1;
        line_y += kSubLineStepFp;
    }
}

void draw_right_text(GXObject *gob, int right_fp, int y_fp, int scale10, bool wavy, const char *text,
                     bool clip_scroll = false) {
    if (!text)
        return;
    const char *line_start = text;
    int line_y = y_fp;
    while (true) {
        const char *nl = std::strchr(line_start, '\n');
        if (!nl) {
            const int w = measure_text_fp(line_start, scale10);
            draw_text(gob, right_fp - w, line_y, scale10, wavy, line_start, clip_scroll);
            break;
        }
        char buf[64];
        const std::size_t len = static_cast<std::size_t>(nl - line_start);
        const std::size_t copy_len = (len < sizeof(buf) - 1) ? len : (sizeof(buf) - 1);
        std::memcpy(buf, line_start, copy_len);
        buf[copy_len] = '\0';
        const int w = measure_text_fp(buf, scale10);
        draw_text(gob, right_fp - w, line_y, scale10, wavy, buf, clip_scroll);
        line_start = nl + 1;
        line_y += kSubLineStepFp;
    }
}

void draw_option_row(GXObject *gob, int y_fp, bool selected, const char *label, const char *value,
                     bool clip_scroll = false) {
    draw_left_text(gob, kLeftMarginFp, y_fp, kSubItemScale10, selected, label, clip_scroll);
    const bool label_multiline = label && std::strchr(label, '\n') != nullptr;
    const bool value_multiline = value && std::strchr(value, '\n') != nullptr;
    const int value_y = (label_multiline && !value_multiline) ? (y_fp + kSubLineStepFp / 2) : y_fp;
    draw_right_text(gob, kRightEdgeFp, value_y, kSubItemScale10, selected, value, clip_scroll);
}

void draw_volume_slider(GXObject *gob, int y_fp, bool selected, int volume_pct) {
    if (volume_pct < 0)
        volume_pct = 0;
    if (volume_pct > 100)
        volume_pct = 100;

    const int bar_x = (108 << 16) - gLevelM1PlayLevelStateFlag;
    constexpr int kBarW = 144 << 16;
    constexpr int kBarH = 10 << 16;
    const int bar_y = y_fp + (1 << 16);

    GFX_DrawRectHelper(bar_x, bar_y, kBarW, kBarH, static_cast<unsigned int>(gMenuHelpBoxTextOriginX),
                       static_cast<unsigned int>(gMenuHelpBoxTextOriginY));

    if (volume_pct > 0) {
        constexpr int kInset = 2 << 16;
        const int max_fill_w = kBarW - kInset * 2;
        const int fill_w = static_cast<int>((static_cast<std::int64_t>(max_fill_w) * volume_pct) / 100);
        if (fill_w > 0) {
            const unsigned int fill_color = selected ? 0x0000e820u : 0x00008818u;
            GFX_DrawRectHelper(bar_x + kInset, bar_y + kInset, fill_w, kBarH - kInset * 2, fill_color, 0x1f001f00u);
        }
    }

    char buf[8];
    std::snprintf(buf, sizeof(buf), "%d", volume_pct);
    draw_right_text(gob, kRightEdgeFp, y_fp, kSubItemScale10, selected, buf);
}

#if !defined(__DREAMCAST__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
const char *output_mode_label(int mode) {
    switch (mode) {
    case GEX_OUTPUT_EXCLUSIVE_FULLSCREEN:
        return "Exclusive\nfullscreen";
    case GEX_OUTPUT_WINDOWED:
        return "Windowed";
    case GEX_OUTPUT_FULLSCREEN_WINDOW:
    default:
        return "Fullscreen\nwindow";
    }
}
#endif

#ifndef __DREAMCAST__
const char *scaling_filter_label(int filter) {
    switch (filter) {
    case GEX_SCALING_BILINEAR:
        return "Bilinear";
    case GEX_SCALING_SHARP_BILINEAR:
        return "Sharp\nbilinear";
    case GEX_SCALING_NEAREST:
    default:
        return "Nearest";
    }
}

const char *upscale_filter_label(int filter) {
    switch (filter) {
    case GEX_UPSCALE_XBRZ:
        return "xBRZ";
    case GEX_UPSCALE_SCALE2X:
        return "Scale2x";
    case GEX_UPSCALE_NONE:
    default:
        return "None";
    }
}

const char *image_fit_label(int fit) {
    switch (fit) {
    case GEX_IMAGE_FIT_CROP:
        return "Crop";
    case GEX_IMAGE_FIT_INTEGER:
        return "Integer";
    case GEX_IMAGE_FIT_FIT:
    default:
        return "Fit";
    }
}

enum VideoOptionId {
    kVidOutputMode = 0,
    kVidWindowedScale,
    kVidAspectRatio,
    kVidImageFit,
    kVidScalingFilter,
    kVidUpscaleFilter,
    kVidDeband,
    kVidFramerate,
    kVidVsync,
    kVidAvoidNotch,
    kVidPerfOverlay,
};

constexpr VideoOptionId kVideoOptions[] = {
#if defined(__ANDROID__)
    kVidAspectRatio, kVidImageFit, kVidScalingFilter, kVidUpscaleFilter, kVidDeband, kVidFramerate, kVidAvoidNotch,
    kVidPerfOverlay,
#elif defined(__EMSCRIPTEN__)
    kVidAspectRatio, kVidImageFit, kVidScalingFilter, kVidUpscaleFilter, kVidDeband, kVidFramerate, kVidPerfOverlay,
#elif defined(GEX_UWP)
    kVidOutputMode,    kVidAspectRatio, kVidImageFit, kVidScalingFilter,
    kVidUpscaleFilter, kVidDeband,      kVidFramerate, kVidVsync,
    kVidPerfOverlay,
#else
    kVidOutputMode,   kVidWindowedScale, kVidAspectRatio, kVidImageFit, kVidScalingFilter,
    kVidUpscaleFilter, kVidDeband,       kVidFramerate,   kVidVsync,    kVidPerfOverlay,
#endif
};

constexpr int kVideoOptionCount = static_cast<int>(sizeof(kVideoOptions) / sizeof(kVideoOptions[0]));
constexpr int kMaxVisibleVideoRows = 4;

void draw_scroll_arrow(int y_px, bool up) {
    // Draw a small centered 3-row green chevron using GFX_DrawRectHelper.
    const unsigned int col = 0x0000e820u;
    for (int i = 0; i < 3; ++i) {
        const int half_w = up ? (2 + i * 3) : (8 - i * 3);
        const int x_fp = ((160 - half_w) << 16) - gLevelM1PlayLevelStateFlag;
        const int w_fp = (half_w * 2) << 16;
        const int y_fp = (y_px + i * 2) << 16;
        GFX_DrawRectHelper(x_fp, y_fp, w_fp, 2 << 16, col, 0x1f001f00u);
    }
}
#endif

const char *aspect_ratio_label(int mode) {
    switch (mode) {
    case GEX_ASPECT_16_9:
        return "16:9";
#ifndef __DREAMCAST__
    case GEX_ASPECT_DISPLAY:
        return "Display";
#endif
    case GEX_ASPECT_ORIGINAL:
    default:
        return "Original";
    }
}

const char *framerate_label(int fps60) {
    return fps60 ? "60 FPS" : "30 FPS";
}

const char *on_off_label(int enabled) {
    return enabled ? "On" : "Off";
}

#ifdef __ANDROID__
const char *touch_pad_style_label(int style) {
    return (style == GEX_TOUCH_PAD_STICK) ? "Stick" : "DPad";
}

const char *touch_haptics_label(int haptics) {
    switch (haptics) {
    case GEX_TOUCH_HAPTICS_OFF:
        return "Off";
    case GEX_TOUCH_HAPTICS_BOTH:
        return "Both";
    case GEX_TOUCH_HAPTICS_PRESS:
    default:
        return "Press";
    }
}
#endif

int item_count_for_page(int page) {
    switch (page) {
    case kPageRoot:
#ifdef __ANDROID__
        return 5; // Video, Audio, Controls, Gameplay, Exit
#else
        return 4; // Video, Audio, Gameplay, Exit
#endif
    case kPageVideo:
#ifdef __DREAMCAST__
        return 4; // Aspect ratio, Framerate, Performance overlay, Back
#else
        return kVideoOptionCount + 1; // Video options + Back
#endif
    case kPageAudio:
        return 4; // Master, Music, SFX, Back
#ifdef __ANDROID__
    case kPageControls:
        return 6; // Pad style, Opacity, Scale, Haptics, Edit layout, Back
#endif
    case kPageGameplay:
#ifdef __DREAMCAST__
        return 5; // Company logos, Intro, Hints in levels, Hints on level map, Back
#else
        return 6; // Company logos, Intro, Hints in levels, Hints on level map, Disconnect pause, Back
#endif
    default:
        return 1;
    }
}

void mark_dirty() {
#ifdef __DREAMCAST__
    g_options_dirty = true;
#else
    gex_settings_save();
    g_options_dirty = false;
#endif
}

void save_if_dirty() {
    if (g_options_dirty) {
        gex_settings_save();
        g_options_dirty = false;
    }
}

void begin_page_transition(int page, int cursor) {
    g_pending_page = page;
    g_pending_cursor = cursor;
    if (page == kPageVideo) {
        g_video_scroll = 0;
        g_video_scroll_y_fp = 0;
    }
    g_fade_state = kFadeOutToPage;
    SND_PlaySoundNoPosition(0x44, 0xff);
    GFX_Fade(6, 0, 0, 0, 0, 0, 0);
}

void begin_exit_transition() {
    g_fade_state = kFadeOutToExit;
    SND_PlaySoundNoPosition(0x44, 0xff);
    GFX_Fade(8, 0, 0, 0, 0, 0, 0);
}

void finish_exit_options_menu(GXObject *gob) {
    gob->set_draw_fn(MainMenuButtonDraw);
    gLevelMapPasswordRestoreMode = 0;
    if (GXObject *b1 = GOB_FindWithWork0(0x7b, 1))
        b1->gob_work7 &= ~1;
    if (GXObject *b2 = GOB_FindWithWork0(0x7b, 2))
        b2->gob_work7 &= ~1;
    if (GXObject *b4 = GOB_FindWithWork0(0x7b, 4)) {
        b4->gob_work7 |= 1;
        b4->set_draw_fn(MainMenuButtonDraw);
    }
    gInputMovementFrozen = 0;
    g_fade_state = kFadeIdle;
    GFX_Fade(8, 0, 255, 0, 255, 0, 255);
}

void adjust_video_option(int row, int delta) {
    GexSettings *s = gex_settings_mut();
#ifdef __DREAMCAST__
    if (row == 0) {
        s->aspect_ratio = (s->aspect_ratio == GEX_ASPECT_16_9) ? GEX_ASPECT_ORIGINAL : GEX_ASPECT_16_9;
        gex_settings_apply_video();
        mark_dirty();
        SND_PlaySoundNoPosition(0x45, 0xff);
    } else if (row == 1) {
        s->framerate_60 = s->framerate_60 ? 0 : 1;
        mark_dirty();
        SND_PlaySoundNoPosition(0x45, 0xff);
    } else if (row == 2) {
        s->performance_overlay = s->performance_overlay ? 0 : 1;
        mark_dirty();
        SND_PlaySoundNoPosition(0x45, 0xff);
    }
    (void)delta;
#else
    if (row < 0 || row >= kVideoOptionCount)
        return;
    switch (kVideoOptions[row]) {
    case kVidOutputMode:
        s->output_mode = (s->output_mode + delta + 3) % 3;
        gex_settings_apply_video();
        break;
    case kVidWindowedScale:
        s->windowed_scale = ((s->windowed_scale - 1 + delta + 16) % 16) + 1;
        gex_settings_apply_video();
        break;
    case kVidAspectRatio:
        s->aspect_ratio = (s->aspect_ratio + delta + 3) % 3;
        gex_settings_apply_video();
        break;
    case kVidImageFit:
        s->image_fit = (s->image_fit + delta + 3) % 3;
        gex_settings_apply_video();
        break;
    case kVidScalingFilter:
        s->scaling_filter = (s->scaling_filter + delta + 3) % 3;
        gex_settings_apply_video();
        break;
    case kVidUpscaleFilter: {
        constexpr GexUpscaleFilter filters[] = {GEX_UPSCALE_NONE, GEX_UPSCALE_XBRZ, GEX_UPSCALE_SCALE2X};
        constexpr int count = sizeof(filters) / sizeof(filters[0]);
        int index = 0;
        for (int i = 1; i < count; ++i)
            if (s->upscale_filter == filters[i])
                index = i;
        s->upscale_filter = filters[(index + delta + count) % count];
        gex_settings_apply_video();
        break;
    }
    case kVidDeband:
        s->deband = s->deband ? 0 : 1;
        gex_settings_apply_video();
        break;
    case kVidFramerate:
        s->framerate_60 = s->framerate_60 ? 0 : 1;
        break;
    case kVidVsync:
        s->vsync = s->vsync ? 0 : 1;
        gex_settings_apply_video();
        break;
    case kVidAvoidNotch:
        s->avoid_notch = s->avoid_notch ? 0 : 1;
        gex_settings_apply_video();
        break;
    case kVidPerfOverlay:
        s->performance_overlay = s->performance_overlay ? 0 : 1;
        break;
    }
    mark_dirty();
    SND_PlaySoundNoPosition(0x45, 0xff);
#endif
}

#ifdef __ANDROID__
void adjust_controls_option(int row, int delta) {
    GexSettings *s = gex_settings_mut();
    if (row == 0) {
        s->touch_dpad_style = s->touch_dpad_style ? 0 : 1;
    } else if (row == 1) {
        int next = s->touch_opacity + delta * 10;
        if (next < 10)
            next = 10;
        if (next > 100)
            next = 100;
        if (next == s->touch_opacity)
            return;
        s->touch_opacity = next;
    } else if (row == 2) {
        int next = s->touch_scale + delta * 10;
        if (next < 70)
            next = 70;
        if (next > 130)
            next = 130;
        if (next == s->touch_scale)
            return;
        s->touch_scale = next;
    } else if (row == 3) {
        s->touch_haptics = (s->touch_haptics + delta + 3) % 3;
    } else {
        return;
    }
    gex_settings_apply_controls();
    mark_dirty();
    SND_PlaySoundNoPosition(0x45, 0xff);
}
#endif

void adjust_audio_option(int row, int delta) {
    GexSettings *s = gex_settings_mut();
    int *target = nullptr;
    if (row == 0)
        target = &s->master_volume;
    else if (row == 1)
        target = &s->music_volume;
    else if (row == 2)
        target = &s->sfx_volume;
    if (!target)
        return;

    int next = *target + delta * 10;
    if (next < 0)
        next = 0;
    if (next > 100)
        next = 100;
    if (next != *target) {
        *target = next;
        gex_settings_apply_audio();
        mark_dirty();
        SND_PlaySoundNoPosition(0x45, 0xff);
    }
}

void adjust_gameplay_option(int row) {
    GexSettings *s = gex_settings_mut();
    if (row == 0)
        s->company_logos = s->company_logos ? 0 : 1;
    else if (row == 1)
        s->intro = s->intro ? 0 : 1;
    else if (row == 2)
        s->hints_in_levels = s->hints_in_levels ? 0 : 1;
    else if (row == 3)
        s->hints_on_level_map = s->hints_on_level_map ? 0 : 1;
#ifndef __DREAMCAST__
    else if (row == 4)
        s->pause_on_controller_disconnect = !s->pause_on_controller_disconnect;
#endif
    else
        return;
    mark_dirty();
    SND_PlaySoundNoPosition(0x45, 0xff);
}

void handle_input(gex::menu::Keys keys) {
    const auto [press_up, press_down, press_left, press_right, press_confirm, press_cancel] = keys;
    const int count = item_count_for_page(g_options_page);

    if (press_up) {
        g_options_cursor = (g_options_cursor + count - 1) % count;
        SND_PlaySoundNoPosition(0x45, 0xff);
        return;
    }
    if (press_down) {
        g_options_cursor = (g_options_cursor + 1) % count;
        SND_PlaySoundNoPosition(0x45, 0xff);
        return;
    }

    if (press_cancel) {
        if (g_options_page == kPageRoot) {
            begin_exit_transition();
        } else {
            begin_page_transition(kPageRoot, g_root_cursor);
        }
        return;
    }

    if (g_options_page == kPageRoot) {
        if (press_confirm) {
            if (g_options_cursor == 0) {
                g_root_cursor = 0;
                begin_page_transition(kPageVideo, 0);
            } else if (g_options_cursor == 1) {
                g_root_cursor = 1;
                begin_page_transition(kPageAudio, 0);
#ifdef __ANDROID__
            } else if (g_options_cursor == 2) {
                g_root_cursor = 2;
                begin_page_transition(kPageControls, 0);
            } else if (g_options_cursor == 3) {
                g_root_cursor = 3;
                begin_page_transition(kPageGameplay, 0);
#else
            } else if (g_options_cursor == 2) {
                g_root_cursor = 2;
                begin_page_transition(kPageGameplay, 0);
#endif
            } else {
                begin_exit_transition();
            }
        }
        return;
    }

    const int back_row = count - 1;
    if (g_options_cursor == back_row) {
        if (press_confirm) {
            begin_page_transition(kPageRoot, g_root_cursor);
        }
        return;
    }

    if (g_options_page == kPageVideo) {
        if (press_left)
            adjust_video_option(g_options_cursor, -1);
        else if (press_right || press_confirm)
            adjust_video_option(g_options_cursor, 1);
    } else if (g_options_page == kPageAudio) {
        if (press_left)
            adjust_audio_option(g_options_cursor, -1);
        else if (press_right)
            adjust_audio_option(g_options_cursor, 1);
#ifdef __ANDROID__
    } else if (g_options_page == kPageControls) {
        if (g_options_cursor == 4) {
            if (press_confirm) {
                SND_PlaySoundNoPosition(0x45, 0xff);
                gex_android_open_touch_editor();
            }
        } else if (press_left) {
            adjust_controls_option(g_options_cursor, -1);
        } else if (press_right || press_confirm) {
            adjust_controls_option(g_options_cursor, 1);
        }
#endif
    } else if (g_options_page == kPageGameplay) {
        if (press_left || press_right || press_confirm)
            adjust_gameplay_option(g_options_cursor);
    }
}

void render_page(GXObject *gob) {
    const GexSettings *s = gex_settings_get();
    constexpr int kTitleY = 32 << 16;
    constexpr int kBackY = 200 << 16;

    if (g_options_page == kPageRoot) {
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Options");
#ifdef __ANDROID__
        static const char *const kLabels[5] = {"Video", "Audio", "Controls", "Gameplay", "Exit"};
        static const int kYs[5] = {66 << 16, 92 << 16, 118 << 16, 144 << 16, 182 << 16};
        for (int i = 0; i < 5; ++i)
            draw_centered_text(gob, kYs[i], kRootItemScale10, g_options_cursor == i, kLabels[i]);
#else
        static const char *const kLabels[4] = {"Video", "Audio", "Gameplay", "Exit"};
        static const int kYs[4] = {74 << 16, 104 << 16, 134 << 16, 178 << 16};
        for (int i = 0; i < 4; ++i)
            draw_centered_text(gob, kYs[i], kRootItemScale10, g_options_cursor == i, kLabels[i]);
#endif
        return;
    }

    if (g_options_page == kPageVideo) {
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Video");
#ifdef __DREAMCAST__
        draw_option_row(gob, 70 << 16, g_options_cursor == 0, "Aspect\nratio", aspect_ratio_label(s->aspect_ratio));
        draw_option_row(gob, 110 << 16, g_options_cursor == 1, "Framerate", framerate_label(s->framerate_60));
        draw_option_row(gob, 144 << 16, g_options_cursor == 2, "Performance\noverlay",
                        on_off_label(s->performance_overlay));

        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == 3, "Back");
#else
        const int max_scroll = std::max(0, kVideoOptionCount - kMaxVisibleVideoRows);
        // Center on a whole row so the resting view never ends on a partially flattened label.
        if (g_options_cursor < kVideoOptionCount)
            g_video_scroll = std::clamp(g_options_cursor - kMaxVisibleVideoRows / 2, 0, max_scroll);

        const int target_y_fp = g_video_scroll * kVideoRowStepFp;
        const int diff_fp = target_y_fp - g_video_scroll_y_fp;
        if (diff_fp != 0) {
            const int adiff = (diff_fp < 0) ? -diff_fp : diff_fp;
            if (adiff <= (1 << 15)) {
                g_video_scroll_y_fp = target_y_fp;
            } else {
                int step = s->framerate_60 ? ((diff_fp * 3) / 16) : ((diff_fp * 3) / 8);
                if (step == 0)
                    step = (diff_fp > 0) ? (1 << 15) : -(1 << 15);
                g_video_scroll_y_fp += step;
            }
        }

        if (g_video_scroll_y_fp > (1 << 15))
            draw_scroll_arrow(44, true);

        char scale_buf[8];
        std::snprintf(scale_buf, sizeof(scale_buf), "%dx", s->windowed_scale);

        for (int idx = 0; idx < kVideoOptionCount; ++idx) {
            const int row_y = (56 << 16) + idx * kVideoRowStepFp - g_video_scroll_y_fp;
            if (row_y + kSubLineStepFp <= kVideoClipMinFp || row_y >= kVideoClipMaxFp)
                continue;
            const bool sel = (g_options_cursor == idx);
            switch (kVideoOptions[idx]) {
            case kVidOutputMode:
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
                draw_option_row(gob, row_y, sel, "Output\nmode", output_mode_label(s->output_mode), true);
#endif
                break;
            case kVidWindowedScale:
                draw_option_row(gob, row_y, sel, "Windowed\nscale", scale_buf, true);
                break;
            case kVidAspectRatio:
                draw_option_row(gob, row_y, sel, "Aspect\nratio", aspect_ratio_label(s->aspect_ratio), true);
                break;
            case kVidImageFit:
                draw_option_row(gob, row_y, sel, "Image fit", image_fit_label(s->image_fit), true);
                break;
            case kVidScalingFilter:
                draw_option_row(gob, row_y, sel, "Scaling\nfilter", scaling_filter_label(s->scaling_filter), true);
                break;
            case kVidUpscaleFilter:
                draw_option_row(gob, row_y, sel, "Upscaling\nfilter", upscale_filter_label(s->upscale_filter), true);
                break;
            case kVidDeband:
                draw_option_row(gob, row_y, sel, "Deband", on_off_label(s->deband), true);
                break;
            case kVidFramerate:
                draw_option_row(gob, row_y, sel, "Framerate", framerate_label(s->framerate_60), true);
                break;
            case kVidVsync:
                draw_option_row(gob, row_y, sel, "VSync", on_off_label(s->vsync), true);
                break;
            case kVidAvoidNotch:
                draw_option_row(gob, row_y, sel, "Avoid\nnotch", on_off_label(s->avoid_notch), true);
                break;
            case kVidPerfOverlay:
                draw_option_row(gob, row_y, sel, "Performance\noverlay", on_off_label(s->performance_overlay), true);
                break;
            }
        }

        if (g_video_scroll_y_fp < max_scroll * kVideoRowStepFp - (1 << 15))
            draw_scroll_arrow(184, false);

        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == kVideoOptionCount, "Back");
#endif
        return;
    }

#ifdef __ANDROID__
    if (g_options_page == kPageControls) {
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Controls");
        char opacity_buf[8];
        char scale_buf[8];
        std::snprintf(opacity_buf, sizeof(opacity_buf), "%d", s->touch_opacity);
        std::snprintf(scale_buf, sizeof(scale_buf), "%d", s->touch_scale);

        draw_option_row(gob, 62 << 16, g_options_cursor == 0, "Pad style", touch_pad_style_label(s->touch_dpad_style));
        draw_option_row(gob, 86 << 16, g_options_cursor == 1, "Opacity", opacity_buf);
        draw_option_row(gob, 110 << 16, g_options_cursor == 2, "Scale", scale_buf);
        draw_option_row(gob, 134 << 16, g_options_cursor == 3, "Haptics", touch_haptics_label(s->touch_haptics));
        draw_centered_text(gob, 164 << 16, kSubItemScale10, g_options_cursor == 4, "Edit layout");

        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == 5, "Back");
        return;
    }
#endif

    if (g_options_page == kPageAudio) {
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Audio");
        constexpr int kRowStartY = 80 << 16;
        constexpr int kRowStepY = 36 << 16;

        draw_text(gob, kLeftMarginFp, kRowStartY + 0 * kRowStepY, kSubItemScale10, g_options_cursor == 0, "Master");
        draw_volume_slider(gob, kRowStartY + 0 * kRowStepY, g_options_cursor == 0, s->master_volume);

        draw_text(gob, kLeftMarginFp, kRowStartY + 1 * kRowStepY, kSubItemScale10, g_options_cursor == 1, "Music");
        draw_volume_slider(gob, kRowStartY + 1 * kRowStepY, g_options_cursor == 1, s->music_volume);

        draw_text(gob, kLeftMarginFp, kRowStartY + 2 * kRowStepY, kSubItemScale10, g_options_cursor == 2, "SFX");
        draw_volume_slider(gob, kRowStartY + 2 * kRowStepY, g_options_cursor == 2, s->sfx_volume);

        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == 3, "Back");
        return;
    }

    if (g_options_page == kPageGameplay) {
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Gameplay");

#ifdef __DREAMCAST__
        constexpr int row_y[] = {56, 94, 118, 156};
#else
        constexpr int row_y[] = {52, 82, 104, 134};
#endif
        draw_option_row(gob, row_y[0] << 16, g_options_cursor == 0, "Company\nlogos", on_off_label(s->company_logos));
        draw_option_row(gob, row_y[1] << 16, g_options_cursor == 1, "Intro", on_off_label(s->intro));
        draw_option_row(gob, row_y[2] << 16, g_options_cursor == 2, "Hints in\nlevels", on_off_label(s->hints_in_levels));
        draw_option_row(gob, row_y[3] << 16, g_options_cursor == 3, "Hints on\nlevel map",
                        on_off_label(s->hints_on_level_map));
#ifndef __DREAMCAST__
        draw_option_row(gob, 164 << 16, g_options_cursor == 4, "Pause on controller\ndisconnect",
                        on_off_label(s->pause_on_controller_disconnect));
#endif

        const int back_row = item_count_for_page(kPageGameplay) - 1;
        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == back_row, "Back");
    }
}

} // namespace

void gex::menu::centered_text(GXObject *font, int center, int y, int scale, bool selected, const char *label) {
    const int width = font ? measure_text_fp(label, scale) : TXT_PixelLength(const_cast<char *>(label));
    draw_text(font, center - width / 2, y, scale, selected, label);
}

void gex::menu::centered_text(GXObject *font, int center, int y, int scale, TextWave wave, const char *label) {
    const int width = font ? measure_text_fp(label, scale) - (scaled_advance_fp(scale) + kExtraGapFp)
                           : TXT_PixelLength(const_cast<char *>(label));
    draw_text(font, center - width / 2, y, scale, wave, label);
}

gex::menu::Keys gex::menu::read_menu_keys() {
    const auto *ctrl = reinterpret_cast<const unsigned char *>(&gInputControllers);
    const auto ch = gInputCharacterCode;
    gInputCharacterCode = 0;
#if defined(__DREAMCAST__) || defined(__ANDROID__)
    constexpr int back = 0x13;
#else
    constexpr int back = 0x15;
#endif
    return {ctrl[0x11] || ch == 0x26,
            ctrl[0x12] || ch == 0x28,
            ctrl[0x0f] || ch == 0x25,
            ctrl[0x10] || ch == 0x27,
            ctrl[0x14] || ch == '\r' || ch == ' ',
            ctrl[back] || ch == 0x1b || ch == 0x08};
}

extern "C" {

void gex_options_menu_enter(void) {
    g_options_from_pause = false;
    g_options_page = kPageRoot;
    g_options_cursor = 0;
    g_root_cursor = 0;
    g_video_scroll = 0;
    g_video_scroll_y_fp = 0;
    g_options_dirty = false;
    g_fade_state = kFadeInPending;
    g_pending_page = kPageRoot;
    g_pending_cursor = 0;
}

} // extern "C"

namespace {
void show_title_buttons() {
    if (GXObject *b1 = GOB_FindWithWork0(0x7b, 1))
        b1->gob_work7 &= ~1;
    if (GXObject *b2 = GOB_FindWithWork0(0x7b, 2))
        b2->gob_work7 &= ~1;
    if (GXObject *b4 = GOB_FindWithWork0(0x7b, 4)) {
        b4->gob_work7 |= 1;
        b4->set_draw_fn(MainMenuButtonDraw);
    }
}

bool update_options(gex::menu::Keys keys) {
    menu_advance_text_wave_phase(0x10000);

    if (g_fade_state == kFadeInPending) {
        gInputCharacterCode = 0;
        g_fade_state = kFadeIdle;
        GFX_Fade(8, 0, 255, 0, 255, 0, 255);
    } else if (g_fade_state == kFadeOutToPage) {
        gInputCharacterCode = 0;
        if (!gObjectPalWaitFadeStateFlag) {
            g_options_page = g_pending_page;
            g_options_cursor = g_pending_cursor;
            g_fade_state = kFadeIdle;
            GFX_Fade(6, 0, 255, 0, 255, 0, 255);
        }
    } else if (g_fade_state == kFadeOutToExit) {
        gInputCharacterCode = 0;
        if (!gObjectPalWaitFadeStateFlag) {
            if (g_options_dirty && gex_platform_save_available()) {
                g_fade_state = kFadeInSaving;
                GFX_Fade(4, 0, 255, 0, 255, 0, 255);
            } else {
                g_options_dirty = false;
                if (!g_options_from_pause)
                    show_title_buttons();
                g_fade_state = kFadeInMainMenu;
                return false;
            }
        }
    } else if (g_fade_state == kFadeInSaving) {
        gInputCharacterCode = 0;
        if (!gObjectPalWaitFadeStateFlag)
            g_fade_state = kSavingCommit;
    } else if (g_fade_state == kSavingCommit) {
        gInputCharacterCode = 0;
        save_if_dirty();
        gTimerCurrentFrameCount = 0;
        g_fade_state = kFadeOutAfterSave;
        GFX_Fade(4, 0, 0, 0, 0, 0, 0);
    } else if (g_fade_state == kFadeOutAfterSave) {
        gInputCharacterCode = 0;
        if (!gObjectPalWaitFadeStateFlag) {
            if (!g_options_from_pause)
                show_title_buttons();
            g_fade_state = kFadeInMainMenu;
            return false;
        }
    } else if (g_fade_state == kFadeInMainMenu) {
        gInputCharacterCode = 0;
        return true;
    } else if ((g_options_from_pause || gGameFrameCounter > gLevelMapPasswordExpiryFrame) &&
               !gObjectPalWaitFadeStateFlag) {
        handle_input(keys);
    } else {
        gInputCharacterCode = 0;
    }

    return false;
}

void render_options(GXObject *gob) {
    if (g_fade_state == kFadeInMainMenu)
        return;
    if (g_fade_state == kFadeInSaving || g_fade_state == kSavingCommit || g_fade_state == kFadeOutAfterSave)
        draw_centered_text(gob, 114 << 16, kSubItemScale10, false, "Saving preferences...");
    else
        render_page(gob);
}
} // namespace

void gex::menu::enter_pause_options() {
    gex_options_menu_enter();
    g_options_from_pause = true;
}

bool gex::menu::update_pause_options(Keys keys) {
    if (!update_options(keys))
        return false;
    GFX_Fade(8, 0, 255, 0, 255, 0, 255);
    return true;
}

void gex::menu::render_pause_options(GXObject *font) {
    render_options(font);
}

extern "C" void OptionsMenuDraw(GXObject *gob) {
    char *oldText = gob->work_ptr_slot<char>(1);
    const int oldX = gob->gob_xpos;
    const int oldY = gob->gob_ypos;
    const int oldFrame = gob->gob_currentFrameIndex;
    const int oldWork7 = gob->gob_work7;
    const bool finished = update_options(gex::menu::read_menu_keys());
    if (!finished)
        render_options(gob);
    gob->set_work_ptr_slot(1, oldText);
    gob->gob_xpos = oldX;
    gob->gob_ypos = oldY;
    gob->gob_currentFrameIndex = oldFrame;
    gob->gob_work7 = oldWork7;
    if (finished) {
        finish_exit_options_menu(gob);
        MainMenuButtonDraw(gob);
    }
}
