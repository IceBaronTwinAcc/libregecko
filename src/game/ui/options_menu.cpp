#include "gex/engine/audio_api.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/render_api.h"
#include "gex/engine/sprite_image.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/input_bindings.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "menu_text.h"
#ifdef __DREAMCAST__
#include "gex/platform/dreamcast_video.h"
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

extern "C" {

extern int gMenuHelpBoxTextOriginX;
extern int gMenuHelpBoxTextOriginY;
extern int gObjectPalWaitFadeStateFlag;
extern int gTimerCurrentFrameCount;
extern unsigned char gGraphicsTexturedQuadAlpha;

void MainMenuButtonDraw(GXObject *);
GXObject *GOB_FindWithWork0(int, int);
GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *);
void graphics_operation_secondary(GXObject *);
void menu_advance_text_wave_phase(int);
void GFX_DrawRectHelper(int, int, int, int, unsigned int, unsigned int);
void GFX_Fade(int duration, int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax);
void TXT_DrawPrintFP(int, int, const char *, ...);
int TXT_PixelLength(char *);
#ifdef GEX_ENABLE_TOUCH_CONTROLS
void gex_touch_open_editor(void);
#endif

} // extern "C"

namespace {

enum OptionsPage {
    kPageRoot = 0,
    kPageVideo = 1,
    kPageAudio = 2,
    kPageGameplay = 3,
    kPageControls = 4,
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

enum ControlsTab {
#ifdef GEX_WII
    kControlsTabKeyboard = -1,
    kControlsTabController = 0,
    kControlsTabGamecube = 1,
    kControlsTabClassic = 2,
    kControlsTabCount = 3,
#elif defined(GEX_WIIU)
    kControlsTabKeyboard = -1,
    kControlsTabController = 0,
    kControlsTabNunchuk = 1,
    kControlsTabCount = 2,
#elif defined(GEX_GAMECUBE)
    kControlsTabKeyboard = -1,
    kControlsTabController = 0,
    kControlsTabCount = 1,
#else
    kControlsTabKeyboard = 0,
    kControlsTabController = 1,
#ifdef GEX_ENABLE_TOUCH_CONTROLS
    kControlsTabTouch = 2,
    kControlsTabCount = 3,
#else
    kControlsTabCount = 2,
#endif
#endif
};

enum ControlsModalMode {
    kControlsModalNone = 0,
    kControlsModalCapture = 1,
    kControlsModalOverlap = 2,
};

enum ControlsItemKind {
    kCtrlItemAction = 0,
    kCtrlItemPreset = 1,
    kCtrlItemDeadzone = 2,
    kCtrlItemStickDpad = 3,
    kCtrlItemTrigger = 4,
    kCtrlItemPauseDisconnect = 5,
    kCtrlItemReset = 6,
};

struct ControlsRowDef {
    ControlsItemKind kind;
    int action; // GexBindAction when kind == kCtrlItemAction
};

constexpr ControlsRowDef kKeyboardRows[] = {
    {kCtrlItemAction, GEX_BIND_UP},           {kCtrlItemAction, GEX_BIND_DOWN},
    {kCtrlItemAction, GEX_BIND_LEFT},         {kCtrlItemAction, GEX_BIND_RIGHT},
    {kCtrlItemAction, GEX_BIND_JUMP},         {kCtrlItemAction, GEX_BIND_WHIP},
    {kCtrlItemAction, GEX_BIND_LASH},         {kCtrlItemAction, GEX_BIND_RUN},
    {kCtrlItemAction, GEX_BIND_PAUSE},        {kCtrlItemAction, GEX_BIND_MENU_UP},
    {kCtrlItemAction, GEX_BIND_MENU_DOWN},    {kCtrlItemAction, GEX_BIND_MENU_LEFT},
    {kCtrlItemAction, GEX_BIND_MENU_RIGHT},   {kCtrlItemAction, GEX_BIND_MENU_CONFIRM},
    {kCtrlItemAction, GEX_BIND_MENU_BACK},    {kCtrlItemReset, -1},
};

constexpr ControlsRowDef kControllerRows[] = {
    {kCtrlItemPreset, -1},
#ifndef __DREAMCAST__
    {kCtrlItemPauseDisconnect, -1},
#endif
    {kCtrlItemAction, GEX_BIND_UP},
    {kCtrlItemAction, GEX_BIND_DOWN},         {kCtrlItemAction, GEX_BIND_LEFT},
    {kCtrlItemAction, GEX_BIND_RIGHT},        {kCtrlItemAction, GEX_BIND_JUMP},
    {kCtrlItemAction, GEX_BIND_WHIP},         {kCtrlItemAction, GEX_BIND_LASH},
    {kCtrlItemAction, GEX_BIND_RUN},          {kCtrlItemAction, GEX_BIND_PAUSE},
    {kCtrlItemAction, GEX_BIND_MENU_UP},      {kCtrlItemAction, GEX_BIND_MENU_DOWN},
    {kCtrlItemAction, GEX_BIND_MENU_LEFT},    {kCtrlItemAction, GEX_BIND_MENU_RIGHT},
    {kCtrlItemAction, GEX_BIND_MENU_CONFIRM}, {kCtrlItemAction, GEX_BIND_MENU_BACK},
    {kCtrlItemDeadzone, -1},                  {kCtrlItemStickDpad, -1},
    {kCtrlItemTrigger, -1},                   {kCtrlItemReset, -1},
};

constexpr int kKeyboardRowCount = static_cast<int>(sizeof(kKeyboardRows) / sizeof(kKeyboardRows[0]));
constexpr int kControllerRowCount = static_cast<int>(sizeof(kControllerRows) / sizeof(kControllerRows[0]));

enum ControlsTabFadeState {
    kTabFadeIdle = 0,
    kTabFadeOut = 1,
    kTabFadeIn = 2,
};

constexpr int kCtrlTabInactiveScaleFp = (6 * 0x10000) / 10;
constexpr int kCtrlTabActiveScaleFp = (8 * 0x10000) / 10;

int g_controls_tab = 0;
int g_controls_pending_tab = 0;
ControlsTabFadeState g_controls_tab_fade_state = kTabFadeIdle;
int g_controls_tab_fade = 0x80;
int g_controls_tab_scale_fp[kControlsTabCount]{};
int g_controls_scroll = 0;
int g_controls_scroll_y_fp = 0;
bool g_controls_chip_editing = false;
int g_controls_chip_cursor = 0;
ControlsModalMode g_controls_modal = kControlsModalNone;
int g_controls_capture_frames = 0;
int g_controls_pending_action = 0;
int g_controls_pending_slot = 0;
uint32_t g_controls_pending_code = 0;
int g_controls_conflict_action = -1;
int g_controls_overlap_cursor = 0;
char g_controls_status_msg[32]{};
int g_controls_status_frames = 0;

bool controls_controller_tab() {
#ifdef GEX_CONSOLE
    return true;
#else
    return g_controls_tab == kControlsTabController;
#endif
}

int controls_profile() {
#ifdef GEX_WII
    constexpr int profiles[] = {GEX_CONTROLLER_WII_NUNCHUK, GEX_CONTROLLER_GAMECUBE, GEX_CONTROLLER_WII_CLASSIC};
    return profiles[g_controls_tab];
#elif defined(GEX_GAMECUBE)
    return GEX_CONTROLLER_GAMECUBE;
#elif defined(GEX_WIIU)
    return g_controls_tab == kControlsTabNunchuk ? GEX_CONTROLLER_WII_NUNCHUK : GEX_CONTROLLER_SHARED;
#else
    return GEX_CONTROLLER_SHARED;
#endif
}

struct ControlsRows {
    const ControlsRowDef *data;
    int count;
};

ControlsRows controls_rows() {
    if (!controls_controller_tab())
        return {kKeyboardRows, kKeyboardRowCount};
#if defined(GEX_WII) || defined(GEX_GAMECUBE) || defined(GEX_WIIU)
#ifdef GEX_WIIU
    const bool digital_controls = controls_profile() == GEX_CONTROLLER_WII_NUNCHUK;
#else
    const bool digital_controls = controls_profile() != GEX_CONTROLLER_GAMECUBE;
#endif
    if (digital_controls) {
        static constexpr auto digital_rows = [] {
            std::array<ControlsRowDef, kControllerRowCount - 1> rows{};
            int index = 0;
            for (auto row : kControllerRows)
                if (row.kind != kCtrlItemTrigger)
                    rows[index++] = row;
            return rows;
        }();
        return {digital_rows.data(), static_cast<int>(digital_rows.size())};
    }
#endif
    return {kControllerRows, kControllerRowCount};
}

const char *controls_code_name(int device, uint32_t code, int profile = controls_profile()) {
#if defined(GEX_WII) || defined(GEX_GAMECUBE) || defined(GEX_WIIU)
#ifdef GEX_WIIU
    if (profile != GEX_CONTROLLER_WII_NUNCHUK)
        return gex_input_code_name(device, code);
#endif
    if (code) {
        if (profile == GEX_CONTROLLER_WII_NUNCHUK) {
            switch (code) {
            case GEX_PAD_UP:
                return "D-Up";
            case GEX_PAD_DOWN:
                return "D-Down";
            case GEX_PAD_LEFT:
                return "D-Left";
            case GEX_PAD_RIGHT:
                return "D-Right";
            case GEX_PAD_LB:
                return "C";
            case GEX_PAD_LT:
                return "Z";
            case GEX_PAD_RT:
                return "B";
            default:
                break;
            }
        } else if (profile == GEX_CONTROLLER_GAMECUBE) {
            if (code == GEX_PAD_WEST)
                return "B";
            if (code == GEX_PAD_EAST)
                return "X";
            if (code == GEX_PAD_RB)
                return "Z";
        } else if (profile == GEX_CONTROLLER_WII_CLASSIC) {
            if (code == GEX_PAD_SOUTH)
                return "B";
            if (code == GEX_PAD_EAST)
                return "A";
            if (code == GEX_PAD_WEST)
                return "Y";
            if (code == GEX_PAD_NORTH)
                return "X";
            if (code == GEX_PAD_LB)
                return "ZL";
            if (code == GEX_PAD_RB)
                return "ZR";
        }
        if (profile != GEX_CONTROLLER_GAMECUBE) {
            if (code == GEX_PAD_START)
                return "+";
            if (code == GEX_PAD_BACK)
                return "-";
        }
        if (code == GEX_PAD_LT)
            return "L";
        if (code == GEX_PAD_RT)
            return "R";
    }
#else
    (void)profile;
#endif
    return gex_input_code_name(device, code);
}

bool g_options_dirty = false;
bool g_options_from_pause = false;
FadeState g_fade_state = kFadeIdle;
int g_pending_page = kPageRoot;
int g_pending_cursor = 0;

int scaled_advance_from_scale_fp(int scale_fp) {
    if (scale_fp > 0 && scale_fp != 0x10000)
        return static_cast<int>((static_cast<std::int64_t>(scale_fp) * kBaseAdvanceFp) >> 16);
    return kBaseAdvanceFp;
}

int scaled_advance_fp(int scale10) {
    if (scale10 != 0 && scale10 != 10)
        return (scale10 * kBaseAdvanceFp) / 10;
    return kBaseAdvanceFp;
}

int measure_text_scale_fp(const char *text, int scale_fp, int extra_gap_fp = kExtraGapFp) {
    if (!text)
        return 0;
    const int adv = scaled_advance_from_scale_fp(scale_fp);
    int total = 0;
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ' ')
            total += (adv >> 1) + extra_gap_fp;
        else if (*p == ':')
            total += ((adv * 3) / 5) + extra_gap_fp;
        else
            total += adv + extra_gap_fp;
    }
    return total;
}

int measure_text_fp(const char *text, int scale10, int extra_gap_fp = kExtraGapFp) {
    if (!text)
        return 0;
    const int adv = scaled_advance_fp(scale10);
    int total = 0;
    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ' ')
            total += (adv >> 1) + extra_gap_fp;
        else if (*p == ':')
            total += ((adv * 3) / 5) + extra_gap_fp;
        else
            total += adv + extra_gap_fp;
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

int g_scroll_clip_top_fp = kVideoClipFullTopFp;
int g_scroll_clip_bot_fp = kVideoClipFullBotFp;
int g_scroll_flatten_span_fp = kVideoFlattenSpanFp;

void set_scroll_clip_bounds(int full_top_fp, int full_bot_fp, int flatten_span_fp) {
    g_scroll_clip_top_fp = full_top_fp;
    g_scroll_clip_bot_fp = full_bot_fp;
    g_scroll_flatten_span_fp = flatten_span_fp;
}

int clipped_y_scale_fp(int line_y_fp, int base_scale_fp) {
    const int clip_min = g_scroll_clip_top_fp - g_scroll_flatten_span_fp;
    const int clip_max = g_scroll_clip_bot_fp + g_scroll_flatten_span_fp;
    if (line_y_fp <= clip_min || line_y_fp >= clip_max)
        return 0;
    if (line_y_fp >= g_scroll_clip_top_fp && line_y_fp <= g_scroll_clip_bot_fp)
        return base_scale_fp;
    const bool top = line_y_fp < g_scroll_clip_top_fp;
    const std::int64_t distance = top ? line_y_fp - clip_min : clip_max - line_y_fp;
    return static_cast<int>(base_scale_fp * distance / g_scroll_flatten_span_fp);
}

int glyph_wave_y(gex::menu::TextWave wave, int x_fp, int y_fp, int glyph) {
    const auto phase = static_cast<unsigned>(x_fp) + static_cast<unsigned>(y_fp) + wave.phase;
    const int coord = static_cast<int>((phase * 0x17u) >> 16);
    return eval_wave_offset(glyph * 0xd + coord) * 3 * wave.scale20 / 20;
}

bool measure_glyph_y_bounds(GXObject *gob, int &rel_top_fp, int &rel_bot_fp) {
    if (!gob)
        return false;
    const int saved_frame = gob->gob_currentFrameIndex;
    gob->gob_currentFrameIndex = 'A' - 0x20;
    GXObFrame *frame = GOB_GetCurrentFrameOrReset(gob);
    gob->gob_currentFrameIndex = saved_frame;
    if (!frame || !frame->extras || !frame->extras[0])
        return false;
    const auto *extra = frame->extras[0];
    if (!extra->image)
        return false;
    const auto img = gex::read_sprite_image_header(extra->image);
    unsigned int drawFlags = (gob->gob_flags >> 2) | extra->flags;
    const int packed_dy = static_cast<int>(static_cast<std::int16_t>(extra->offset & 0xffffu)) << 16;
    int top = ((drawFlags & 0x40000000u) == 0) ? img.y_offset : (img.height - img.y_offset);
    if ((drawFlags & 0x10000000u) == 0)
        top += packed_dy;
    else
        top = -top - packed_dy;
    drawFlags ^= drawFlags * 4u;
    int bot;
    if ((drawFlags & 0x40000000u) == 0) {
        bot = top + img.height;
    } else {
        bot = top;
        top -= img.height;
    }
    rel_top_fp = top;
    rel_bot_fp = bot;
    return true;
}

void draw_text_scale_fp(GXObject *gob, int x_fp, int y_fp, int scale_fp, int adv, gex::menu::TextWave wave,
                        const char *text, bool clip_scroll = false, bool selected = false,
                        int extra_gap_fp = kExtraGapFp) {
    if (!text)
        return;
    if (!gob) {
        TXT_DrawPrintFP(x_fp, y_fp, selected ? "> %s" : "%s", text);
        return;
    }

    const int scaleFp = (scale_fp > 0) ? scale_fp : 0x10000;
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

    gob->gob_xScale = scaleFp;
    gob->gob_yScale = yScaleFp;
    gob->gob_xpos = x_fp;
    gob->gob_ypos = y_fp;
    gob->gob_lastDrawX = x_fp;
    gob->gob_lastDrawY = y_fp;

    for (const char *p = text; *p != '\0'; ++p) {
        if (*p == ' ') {
            const int step = (adv >> 1) + extra_gap_fp;
            gob->gob_xpos += step;
            gob->gob_lastDrawX += step;
            continue;
        }

        if (*p == '?') {
            // The title font has no visible question mark; use the HUD glyph in its place.
            TXT_DrawPrintFP(gob->gob_xpos - (3 << 16), y_fp - (6 << 16), "?");
            gob->gob_xpos += adv + extra_gap_fp;
            gob->gob_lastDrawX += adv + extra_gap_fp;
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

            const int lowDy = -static_cast<int>((static_cast<std::int64_t>(2 << 16) * scaleFp) >> 16);
            const int highDy = -static_cast<int>((static_cast<std::int64_t>(8 << 16) * scaleFp) >> 16);

            gob->gob_ypos = baseY + lowDy;
            gob->gob_lastDrawY = baseY + lowDy;
            graphics_operation_secondary(gob);

            gob->gob_ypos = baseY + highDy;
            gob->gob_lastDrawY = baseY + highDy;
            graphics_operation_secondary(gob);

            const int step = colonAdv + extra_gap_fp;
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

        const int step = adv + extra_gap_fp;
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

void draw_text(GXObject *gob, int x_fp, int y_fp, int scale10, gex::menu::TextWave wave, const char *text,
               bool clip_scroll = false, bool selected = false, int extra_gap_fp = kExtraGapFp) {
    const int scaleFp = (scale10 > 0 && scale10 != 10) ? ((scale10 * 0x10000) / 10) : 0x10000;
    const int adv = scaled_advance_fp(scale10);
    draw_text_scale_fp(gob, x_fp, y_fp, scaleFp, adv, wave, text, clip_scroll, selected, extra_gap_fp);
}

void draw_text(GXObject *gob, int x_fp, int y_fp, int scale10, bool selected, const char *text,
               bool clip_scroll = false, int extra_gap_fp = kExtraGapFp) {
    const gex::menu::TextWave wave{selected ? gMenuMainTextWavePhase : 0xffffffffu, 2 * scale10};
    draw_text(gob, x_fp, y_fp, scale10, wave, text, clip_scroll, selected, extra_gap_fp);
}

void draw_centered_text(GXObject *gob, int y_fp, int scale10, bool wavy, const char *text,
                        bool clip_scroll = false) {
    const int width = gob ? measure_text_fp(text, scale10) : TXT_PixelLength(const_cast<char *>(text));
    draw_text(gob, (kScreenWidthFp - width) / 2, y_fp, scale10, wavy, text, clip_scroll);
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

#if !defined(__DREAMCAST__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(GEX_CONSOLE)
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
    kVidRenderer = -1,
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
#ifdef GEX_HAVE_BGFX
    kVidRenderer,
#endif
#if defined(__ANDROID__)
    kVidAspectRatio, kVidImageFit,  kVidScalingFilter, kVidUpscaleFilter,
    kVidDeband,      kVidFramerate, kVidAvoidNotch,    kVidPerfOverlay,
#elif defined(__EMSCRIPTEN__)
    kVidAspectRatio, kVidImageFit, kVidScalingFilter, kVidUpscaleFilter, kVidDeband, kVidFramerate, kVidPerfOverlay,
#elif defined(GEX_UWP)
    kVidOutputMode, kVidAspectRatio, kVidImageFit, kVidScalingFilter, kVidUpscaleFilter,
    kVidDeband,     kVidFramerate,   kVidVsync,    kVidPerfOverlay,
#elif defined(GEX_WIIU)
    kVidAspectRatio, kVidImageFit,  kVidScalingFilter, kVidUpscaleFilter,
    kVidDeband,      kVidFramerate, kVidVsync,         kVidPerfOverlay,
#elif defined(GEX_WII) || defined(GEX_GAMECUBE)
    kVidAspectRatio,
    kVidFramerate,
    kVidPerfOverlay,
#else
    kVidOutputMode,    kVidWindowedScale, kVidAspectRatio, kVidImageFit, kVidScalingFilter,
    kVidUpscaleFilter, kVidDeband,        kVidFramerate,   kVidVsync,    kVidPerfOverlay,
#endif
};

constexpr int kVideoOptionCount = static_cast<int>(sizeof(kVideoOptions) / sizeof(kVideoOptions[0]));
constexpr int kMaxVisibleVideoRows = 4;
#endif

void draw_scroll_arrow(int y_px, bool up, unsigned char opacity = 255) {
    // Draw a small centered 3-row green chevron.
    const unsigned int col = 0x0000e820u;
    for (int i = 0; i < 3; ++i) {
        const int half_w = up ? (2 + i * 3) : (8 - i * 3);
        const int x_fp = ((160 - half_w) << 16) - gLevelM1PlayLevelStateFlag;
        const int w_fp = (half_w * 2) << 16;
        const int y_fp = (y_px + i * 2) << 16;
        if (opacity < 255)
            gex::draw_alpha_rect(x_fp, y_fp, w_fp, 2 << 16, col, opacity);
        else
            GFX_DrawRectHelper(x_fp, y_fp, w_fp, 2 << 16, col, 0x1f001f00u);
    }
}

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

#ifdef GEX_ENABLE_TOUCH_CONTROLS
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

#ifdef GEX_GAMECUBE
constexpr int kGameplayFirstOption = 2;
#else
constexpr int kGameplayFirstOption = 0;
#endif

int item_count_for_page(int page) {
    switch (page) {
    case kPageRoot:
        return 5; // Video, Audio, Gameplay, Controls, Exit
    case kPageVideo:
#ifdef __DREAMCAST__
        return 5; // Aspect ratio, Framerate, Performance overlay, Refresh rate, Back
#else
        return kVideoOptionCount + 1; // Video options + Back
#endif
    case kPageAudio:
        return 4; // Master, Music, SFX, Back
    case kPageControls:
        if (g_controls_tab == kControlsTabKeyboard || controls_controller_tab())
            return controls_rows().count + 1;
#ifdef GEX_ENABLE_TOUCH_CONTROLS
        return 4; // Opacity, Haptics, Edit layout, Back
#else
        return 1;
#endif
    case kPageGameplay:
        return 5 - kGameplayFirstOption;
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
        if (!gex_settings_save())
            std::fputs("Could not save game settings\n", stderr);
        g_options_dirty = false;
    }
}

void reset_controls_ui_state(bool select_active_device) {
    if (select_active_device) {
#ifdef GEX_WII
        const int profile = gex_input_controller_profile();
        g_controls_tab = profile == GEX_CONTROLLER_GAMECUBE      ? kControlsTabGamecube
                         : profile == GEX_CONTROLLER_WII_CLASSIC ? kControlsTabClassic
                                                                 : kControlsTabController;
#elif defined(GEX_WIIU)
        g_controls_tab =
            gex_input_controller_profile() == GEX_CONTROLLER_WII_NUNCHUK ? kControlsTabNunchuk : kControlsTabController;
#elif defined(GEX_GAMECUBE)
        g_controls_tab = kControlsTabController;
#else
        g_controls_tab = (gex_input_last_device() == GEX_INPUT_DEVICE_CONTROLLER) ? kControlsTabController
                                                                                  : kControlsTabKeyboard;
#endif
        g_controls_pending_tab = g_controls_tab;
        g_controls_tab_fade_state = kTabFadeIdle;
        g_controls_tab_fade = 0x80;
        for (int t = 0; t < kControlsTabCount; ++t)
            g_controls_tab_scale_fp[t] = (t == g_controls_tab) ? kCtrlTabActiveScaleFp : kCtrlTabInactiveScaleFp;
    }
    g_controls_scroll = 0;
    g_controls_scroll_y_fp = 0;
    g_controls_chip_editing = false;
    g_controls_chip_cursor = 0;
    g_controls_modal = kControlsModalNone;
    g_controls_capture_frames = 0;
    g_controls_conflict_action = -1;
    g_controls_overlap_cursor = 0;
    g_controls_status_msg[0] = '\0';
    g_controls_status_frames = 0;
    gex_input_capture_cancel();
    (void)gex_input_consume_ui_clear();
    (void)gex_input_consume_ui_tab();
}

void begin_controls_tab_switch(int delta) {
    const int base_tab = (g_controls_tab_fade_state == kTabFadeOut) ? g_controls_pending_tab : g_controls_tab;
    const int next_tab = (base_tab + delta + kControlsTabCount) % kControlsTabCount;
    g_controls_pending_tab = next_tab;
    if (next_tab == g_controls_tab && g_controls_tab_fade_state == kTabFadeIdle)
        return;
    g_controls_tab_fade_state = kTabFadeOut;
    g_controls_chip_editing = false;
    SND_PlaySoundNoPosition(0x45, 0xff);
}

void step_controls_transitions() {
    if (g_options_page != kPageControls)
        return;
    const bool fps60 = gex_settings_framerate_60() != 0;
    const int fade_step = fps60 ? 22 : 43;

    if (g_controls_tab_fade_state == kTabFadeOut) {
        g_controls_tab_fade = std::max(0, g_controls_tab_fade - fade_step);
        if (g_controls_tab_fade == 0) {
            g_controls_tab = g_controls_pending_tab;
            reset_controls_ui_state(false);
            g_options_cursor = 0;
            g_controls_tab_fade_state = kTabFadeIn;
        }
    } else if (g_controls_tab_fade_state == kTabFadeIn) {
        g_controls_tab_fade = std::min(0x80, g_controls_tab_fade + fade_step);
        if (g_controls_tab_fade == 0x80)
            g_controls_tab_fade_state = kTabFadeIdle;
    }

    const int visual_tab = (g_controls_tab_fade_state == kTabFadeOut) ? g_controls_pending_tab : g_controls_tab;
    for (int t = 0; t < kControlsTabCount; ++t) {
        const int target = (t == visual_tab) ? kCtrlTabActiveScaleFp : kCtrlTabInactiveScaleFp;
        if (g_controls_tab_scale_fp[t] <= 0) {
            g_controls_tab_scale_fp[t] = target;
            continue;
        }
        const int diff = target - g_controls_tab_scale_fp[t];
        if (diff != 0) {
            const int adiff = (diff < 0) ? -diff : diff;
            if (adiff <= 0x0180) {
                g_controls_tab_scale_fp[t] = target;
            } else {
                int step = fps60 ? ((diff * 3) / 8) : ((diff * 3) / 4);
                if (step == 0)
                    step = (diff > 0) ? 0x0180 : -0x0180;
                g_controls_tab_scale_fp[t] += step;
            }
        }
    }
}

void set_controls_status(const char *msg) {
    if (!msg)
        return;
    std::snprintf(g_controls_status_msg, sizeof(g_controls_status_msg), "%s", msg);
    g_controls_status_frames = gex_settings_framerate_60() ? 90 : 45;
}

void begin_page_transition(int page, int cursor) {
    g_pending_page = page;
    g_pending_cursor = cursor;
    if (page == kPageVideo) {
        g_video_scroll = 0;
        g_video_scroll_y_fp = 0;
    } else if (page == kPageControls) {
        reset_controls_ui_state(true);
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
    } else if (row == 3 && gex::dc::supports_50hz()) {
        s->dreamcast_refresh_hz = s->dreamcast_refresh_hz == 50 ? 60 : 50;
        mark_dirty();
        SND_PlaySoundNoPosition(0x45, 0xff);
    }
    (void)delta;
#else
    if (row < 0 || row >= kVideoOptionCount)
        return;
    switch (kVideoOptions[row]) {
    case kVidRenderer: {
        const int count = gex::graphics_api_count();
        auto api = static_cast<gex::GraphicsApi>(s->renderer_api);
        if (api == gex::GraphicsApi::automatic)
            api = gex::active_graphics_api();
        int index = 0;
        for (int i = 1; i < count; ++i)
            if (gex::graphics_api_at(i) == api)
                index = i;
        s->renderer_api = static_cast<int>(gex::graphics_api_at((index + delta + count) % count));
        break;
    }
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

#ifdef GEX_ENABLE_TOUCH_CONTROLS
void adjust_controls_option(int row, int delta) {
    GexSettings *s = gex_settings_mut();
    if (row == 0) {
        int next = s->touch_opacity + delta * 10;
        if (next > 100)
            next = 10;
        else if (next < 10)
            next = 100;
        s->touch_opacity = next;
    } else if (row == 1) {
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
    row += kGameplayFirstOption;
    GexSettings *s = gex_settings_mut();
    if (row == 0)
        s->company_logos = s->company_logos ? 0 : 1;
    else if (row == 1)
        s->intro = s->intro ? 0 : 1;
    else if (row == 2)
        s->hints_in_levels = s->hints_in_levels ? 0 : 1;
    else if (row == 3)
        s->hints_on_level_map = s->hints_on_level_map ? 0 : 1;
    else
        return;
    mark_dirty();
    SND_PlaySoundNoPosition(0x45, 0xff);
}

void handle_controls_input(gex::menu::Keys keys) {
    const auto [press_up, press_down, press_left, press_right, press_confirm, press_cancel] = keys;
    GexSettings *s = gex_settings_mut();
    auto *bindings = gex_settings_controller_bindings_mut(controls_profile());
    const int device = controls_controller_tab() ? GEX_INPUT_DEVICE_CONTROLLER : GEX_INPUT_DEVICE_KEYBOARD;

    if (g_controls_status_frames > 0)
        --g_controls_status_frames;

    if (g_controls_modal == kControlsModalCapture) {
        (void)gex_input_consume_ui_clear();
        (void)gex_input_consume_ui_tab();
        uint32_t captured = 0;
        if (gex_input_capture_poll(&captured)) {
            const int conflict = gex_input_bindings_find_overlap(bindings, device, g_controls_pending_action, captured);
            if (conflict >= 0) {
                g_controls_pending_code = captured;
                g_controls_conflict_action = conflict;
                g_controls_overlap_cursor = 0;
                g_controls_modal = kControlsModalOverlap;
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else {
                gex_input_bindings_apply(bindings, device, g_controls_pending_action, g_controls_pending_slot, captured,
                                         GEX_OVERLAP_ALLOW);
                gex_settings_apply_controls();
                mark_dirty();
                g_controls_modal = kControlsModalNone;
                SND_PlaySoundNoPosition(0x45, 0xff);
            }
            return;
        }
        if (--g_controls_capture_frames <= 0) {
            gex_input_capture_cancel();
            g_controls_modal = kControlsModalNone;
            set_controls_status("Cancelled");
            SND_PlaySoundNoPosition(0x44, 0xff);
        }
        return;
    }

    if (g_controls_modal == kControlsModalOverlap) {
        (void)gex_input_consume_ui_clear();
        (void)gex_input_consume_ui_tab();
        if (press_left || press_up) {
            g_controls_overlap_cursor = (g_controls_overlap_cursor + 2) % 3;
            SND_PlaySoundNoPosition(0x45, 0xff);
            return;
        }
        if (press_right || press_down) {
            g_controls_overlap_cursor = (g_controls_overlap_cursor + 1) % 3;
            SND_PlaySoundNoPosition(0x45, 0xff);
            return;
        }
        if (press_cancel) {
            g_controls_modal = kControlsModalNone;
            SND_PlaySoundNoPosition(0x44, 0xff);
            return;
        }
        if (press_confirm) {
            const int mode = (g_controls_overlap_cursor == 0)
                                 ? GEX_OVERLAP_SWAP
                                 : ((g_controls_overlap_cursor == 1) ? GEX_OVERLAP_REPLACE : GEX_OVERLAP_ALLOW);
            if (gex_input_bindings_apply(bindings, device, g_controls_pending_action, g_controls_pending_slot,
                                         g_controls_pending_code, mode)) {
                gex_settings_apply_controls();
                mark_dirty();
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else {
                set_controls_status("Confirm required!");
                SND_PlaySoundNoPosition(0x44, 0xff);
            }
            g_controls_modal = kControlsModalNone;
        }
        return;
    }

    const bool is_kb_or_pad = (g_controls_tab == kControlsTabKeyboard || controls_controller_tab());
    const auto [rows, row_count] = controls_rows();

    if (g_controls_chip_editing && is_kb_or_pad && g_options_cursor >= 0 && g_options_cursor < row_count) {
        (void)gex_input_consume_ui_tab();
        const ControlsRowDef &row = rows[g_options_cursor];
        const int bind_count = gex_input_bindings_count(bindings, device, row.action);
        const int chip_total = (bind_count < GEX_BIND_MAX_SLOTS) ? (bind_count + 1) : bind_count;
        if (g_controls_chip_cursor >= chip_total)
            g_controls_chip_cursor = chip_total - 1;
        if (g_controls_chip_cursor < 0)
            g_controls_chip_cursor = 0;

        if (gex_input_consume_ui_clear()) {
            if (g_controls_chip_cursor < bind_count) {
                if (gex_input_bindings_remove(bindings, device, row.action, g_controls_chip_cursor)) {
                    gex_settings_apply_controls();
                    mark_dirty();
                    SND_PlaySoundNoPosition(0x45, 0xff);
                } else {
                    set_controls_status("Confirm required!");
                    SND_PlaySoundNoPosition(0x44, 0xff);
                }
            }
            return;
        }
        if (press_left) {
            g_controls_chip_cursor = (g_controls_chip_cursor + chip_total - 1) % chip_total;
            SND_PlaySoundNoPosition(0x45, 0xff);
            return;
        }
        if (press_right) {
            g_controls_chip_cursor = (g_controls_chip_cursor + 1) % chip_total;
            SND_PlaySoundNoPosition(0x45, 0xff);
            return;
        }
        if (press_confirm) {
            g_controls_pending_action = row.action;
            g_controls_pending_slot = g_controls_chip_cursor;
            g_controls_capture_frames = gex_settings_framerate_60() ? 180 : 90;
            g_controls_modal = kControlsModalCapture;
            if (controls_controller_tab())
                gex_input_capture_controller(controls_profile());
            else
                gex_input_capture_begin(device);
            SND_PlaySoundNoPosition(0x45, 0xff);
            return;
        }
        if (press_cancel || press_up || press_down) {
            g_controls_chip_editing = false;
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        return;
    }

    (void)gex_input_consume_ui_clear();
    const int tab_shortcut = gex_input_consume_ui_tab();
    if (tab_shortcut != 0) {
        begin_controls_tab_switch(tab_shortcut);
        return;
    }
    if (press_left || press_right) {
        begin_controls_tab_switch(press_left ? -1 : 1);
        return;
    }

    if (g_controls_tab_fade_state == kTabFadeOut) {
        if (press_cancel) {
            reset_controls_ui_state(false);
            begin_page_transition(kPageRoot, g_root_cursor);
        }
        return;
    }

    const int count = item_count_for_page(kPageControls);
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
        reset_controls_ui_state(false);
        begin_page_transition(kPageRoot, g_root_cursor);
        return;
    }

    // Last row: Back
    if (g_options_cursor == count - 1) {
        if (press_confirm) {
            reset_controls_ui_state(false);
            begin_page_transition(kPageRoot, g_root_cursor);
        }
        return;
    }

#ifdef GEX_ENABLE_TOUCH_CONTROLS
    if (g_controls_tab == kControlsTabTouch) {
        const int touch_row = g_options_cursor;
        if (touch_row == 2) {
            if (press_confirm) {
                SND_PlaySoundNoPosition(0x45, 0xff);
                gex_touch_open_editor();
            }
        } else if (press_confirm) {
            adjust_controls_option(touch_row, 1);
        }
        return;
    }
#endif

    const int idx = g_options_cursor;
    if (idx < 0 || idx >= row_count)
        return;
    const ControlsRowDef &row = rows[idx];

    switch (row.kind) {
    case kCtrlItemAction:
        if (press_confirm) {
            g_controls_chip_editing = true;
            g_controls_chip_cursor = 0;
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    case kCtrlItemPreset:
        if (press_confirm) {
            const int cur = gex_input_bindings_detect_controller_preset(bindings, controls_profile());
            const int next = (cur < 0) ? GEX_PAD_PRESET_DEFAULT
                                       : ((cur + 1) % GEX_PAD_PRESET_COUNT);
            gex_input_bindings_set_controller_preset(bindings, controls_profile(), next);
            gex_settings_apply_controls();
            mark_dirty();
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    case kCtrlItemDeadzone:
        if (press_confirm) {
            int next = bindings->pad_deadzone + 5;
            if (next > 80)
                next = 10;
            bindings->pad_deadzone = next;
            mark_dirty();
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    case kCtrlItemStickDpad:
        if (press_confirm) {
            bindings->pad_stick_as_dpad = bindings->pad_stick_as_dpad ? 0 : 1;
            mark_dirty();
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    case kCtrlItemTrigger:
        if (press_confirm) {
            int next = bindings->pad_trigger_threshold + 5;
            if (next > 90)
                next = 10;
            bindings->pad_trigger_threshold = next;
            mark_dirty();
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    case kCtrlItemPauseDisconnect:
        if (press_confirm) {
            s->pause_on_controller_disconnect = !s->pause_on_controller_disconnect;
            mark_dirty();
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    case kCtrlItemReset:
        if (press_confirm) {
            if (controls_controller_tab()) {
                gex_input_bindings_set_controller_preset(bindings, controls_profile(), GEX_PAD_PRESET_DEFAULT);
                bindings->pad_deadzone = 30;
                bindings->pad_stick_as_dpad = 1;
                bindings->pad_trigger_threshold = 25;
            } else {
                gex_input_bindings_set_kb_defaults(bindings);
            }
            gex_settings_apply_controls();
            mark_dirty();
            set_controls_status("Defaults restored");
            SND_PlaySoundNoPosition(0x45, 0xff);
        }
        break;
    }
}

void handle_input(gex::menu::Keys keys) {
    if (g_options_page == kPageControls) {
        handle_controls_input(keys);
        return;
    }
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
            } else if (g_options_cursor == 2) {
                g_root_cursor = 2;
                begin_page_transition(kPageControls, 0);
            } else if (g_options_cursor == 3) {
                g_root_cursor = 3;
                begin_page_transition(kPageGameplay, 0);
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
        static const char *const kLabels[5] = {"Video", "Audio", "Controls", "Misc.", "Exit"};
        static const int kYs[5] = {66 << 16, 92 << 16, 118 << 16, 144 << 16, 182 << 16};
        for (int i = 0; i < 5; ++i)
            draw_centered_text(gob, kYs[i], kRootItemScale10, g_options_cursor == i, kLabels[i]);
        return;
    }

    if (g_options_page == kPageVideo) {
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Video");
#ifdef __DREAMCAST__
        draw_option_row(gob, 64 << 16, g_options_cursor == 0, "Aspect\nratio", aspect_ratio_label(s->aspect_ratio));
        draw_option_row(gob, 99 << 16, g_options_cursor == 1, "Framerate", framerate_label(s->framerate_60));
        draw_option_row(gob, 124 << 16, g_options_cursor == 2, "Performance\noverlay",
                        on_off_label(s->performance_overlay));
        draw_option_row(gob, 165 << 16, g_options_cursor == 3, "Refresh rate",
                        gex::dc::supports_50hz() && s->dreamcast_refresh_hz == 50 ? "50Hz" : "60Hz");

        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == 4, "Back");
#else
        set_scroll_clip_bounds(kVideoClipFullTopFp, kVideoClipFullBotFp, kVideoFlattenSpanFp);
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
            case kVidRenderer:
                draw_option_row(gob, row_y, sel, "Renderer", gex::graphics_api_name(gex::active_graphics_api()), true);
                break;
            case kVidOutputMode:
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(GEX_CONSOLE)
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

    if (g_options_page == kPageControls) {
        constexpr int kCtrlYShiftPx = 10;
        constexpr int kCtrlTabMidY = (56 + kCtrlYShiftPx) << 16;
        constexpr int kCtrlTabExtraGapFp = 0;
        constexpr int kCtrlRowScale10 = kSubItemScale10;
        constexpr int kCtrlChipScale10 = 6;
        constexpr int kCtrlChipExtraGapFp = 0;
        constexpr int kCtrlRowStepFp = 22 << 16;
        constexpr int kCtrlMaxVisible = 5;
        constexpr int kCtrlFirstRowY = (74 + kCtrlYShiftPx) << 16;
        constexpr int kCtrlClipFullTopFp = kCtrlFirstRowY;
        constexpr int kCtrlClipFullBotFp = kCtrlFirstRowY + (kCtrlMaxVisible - 1) * kCtrlRowStepFp;
        constexpr int kCtrlFlattenSpanFp = 14 << 16;
        constexpr int kCtrlClipMinFp = kCtrlClipFullTopFp - kCtrlFlattenSpanFp;
        constexpr int kCtrlClipMaxFp = kCtrlClipFullBotFp + kCtrlFlattenSpanFp;
        constexpr int kCtrlFooterY = (184 + kCtrlYShiftPx - 2) << 16;
        constexpr int kCtrlBackY = kBackY + (kCtrlYShiftPx << 16);

        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Controls");

        // The active tab smoothly enlarges.
        static const char *const kTabLabels[kControlsTabCount] = {
#ifdef GEX_WII
            "Nunchuck",
            "Gamecube",
            "Classic",
#elif defined(GEX_GAMECUBE)
            "Gamecube",
#elif defined(GEX_WIIU)
            "Controller",
            "Nunchuck",
#else
            "Keyboard",
            "Controller",
#ifdef GEX_ENABLE_TOUCH_CONTROLS
            "Touch",
#endif
#endif
        };
        const int visual_tab = (g_controls_tab_fade_state == kTabFadeOut) ? g_controls_pending_tab : g_controls_tab;
        int tab_widths[kControlsTabCount]{};
        int total_tab_w = 0;
        for (int t = 0; t < kControlsTabCount; ++t) {
            const int scale_fp =
                (g_controls_tab_scale_fp[t] > 0)
                    ? g_controls_tab_scale_fp[t]
                    : ((visual_tab == t) ? kCtrlTabActiveScaleFp : kCtrlTabInactiveScaleFp);
            tab_widths[t] = measure_text_scale_fp(kTabLabels[t], scale_fp, kCtrlTabExtraGapFp);
            total_tab_w += tab_widths[t];
        }
        const int tab_gap_fp = (kControlsTabCount == 3) ? (14 << 16) : (24 << 16);
        const int bar_total_w = total_tab_w + tab_gap_fp * (kControlsTabCount - 1);
        int tab_x = (kScreenWidthFp - bar_total_w) / 2;

        for (int t = 0; t < kControlsTabCount; ++t) {
            const int scale_fp =
                (g_controls_tab_scale_fp[t] > 0)
                    ? g_controls_tab_scale_fp[t]
                    : ((visual_tab == t) ? kCtrlTabActiveScaleFp : kCtrlTabInactiveScaleFp);
            const int adv = scaled_advance_from_scale_fp(scale_fp);
            const int tab_y = kCtrlTabMidY - static_cast<int>((static_cast<std::int64_t>(scale_fp) * 0x88000) >> 16);
            const int wave_scale20 = static_cast<int>((static_cast<std::int64_t>(scale_fp) * 20) >> 16);
            const gex::menu::TextWave wave{0xffffffffu, wave_scale20};
            draw_text_scale_fp(gob, tab_x + adv / 2, tab_y, scale_fp, adv, wave, kTabLabels[t], false, false,
                               kCtrlTabExtraGapFp);
            tab_x += tab_widths[t] + tab_gap_fp;
        }

        const int back_row = item_count_for_page(kPageControls) - 1;

        // Transparent alpha fade scoped to tab content so "Controls", tabs, and "Back" stay unaffected.
        if (g_controls_tab_fade > 0) {
            const unsigned char tab_alpha =
                (g_controls_tab_fade >= 0x80) ? 255 : static_cast<unsigned char>((g_controls_tab_fade * 255) / 0x80);
            const unsigned char saved_quad_alpha = gGraphicsTexturedQuadAlpha;
            gGraphicsTexturedQuadAlpha = tab_alpha;

            const auto draw_tab_rect = [&](int x, int y, int w, int h, unsigned int color, unsigned int flags) {
                if (tab_alpha >= 255) {
                    GFX_DrawRectHelper(x, y, w, h, color, flags);
                    return;
                }
                const unsigned int base_alpha = (flags & 0x8080u) ? 128u : 255u;
                const auto opacity = static_cast<std::uint8_t>((base_alpha * tab_alpha) / 255u);
                if (opacity > 0)
                    gex::draw_alpha_rect(x, y, w, h, color, opacity);
            };

            bool rendered_touch = false;
#ifdef GEX_ENABLE_TOUCH_CONTROLS
            if (g_controls_tab == kControlsTabTouch) {
                rendered_touch = true;
                char opacity_buf[8];
                std::snprintf(opacity_buf, sizeof(opacity_buf), "%d", s->touch_opacity);

                draw_option_row(gob, (86 + kCtrlYShiftPx) << 16, g_options_cursor == 0, "Opacity", opacity_buf);
                draw_option_row(gob, (114 + kCtrlYShiftPx) << 16, g_options_cursor == 1, "Haptics",
                                touch_haptics_label(s->touch_haptics));
                draw_centered_text(gob, (146 + kCtrlYShiftPx) << 16, kSubItemScale10, g_options_cursor == 2,
                                   "Edit layout");
            }
#endif

            if (!rendered_touch) {
                const auto *bindings = gex_settings_controller_bindings(controls_profile());
                const int device = controls_controller_tab() ? GEX_INPUT_DEVICE_CONTROLLER : GEX_INPUT_DEVICE_KEYBOARD;
                const auto [rows, row_count] = controls_rows();
                const int max_scroll = std::max(0, row_count - kCtrlMaxVisible);

                if (g_options_cursor >= 0 && g_options_cursor < row_count)
                    g_controls_scroll = std::clamp(g_options_cursor - kCtrlMaxVisible / 2, 0, max_scroll);

                const int target_y_fp = g_controls_scroll * kCtrlRowStepFp;
                const int diff_fp = target_y_fp - g_controls_scroll_y_fp;
                if (diff_fp != 0) {
                    const int adiff = (diff_fp < 0) ? -diff_fp : diff_fp;
                    if (adiff <= (1 << 15)) {
                        g_controls_scroll_y_fp = target_y_fp;
                    } else {
                        int step = s->framerate_60 ? ((diff_fp * 3) / 16) : ((diff_fp * 3) / 8);
                        if (step == 0)
                            step = (diff_fp > 0) ? (1 << 15) : -(1 << 15);
                        g_controls_scroll_y_fp += step;
                    }
                }

                set_scroll_clip_bounds(kCtrlClipFullTopFp, kCtrlClipFullBotFp, kCtrlFlattenSpanFp);

                if (g_controls_scroll_y_fp > (1 << 15))
                    draw_scroll_arrow(63 + kCtrlYShiftPx, true, tab_alpha);

                int ctrl_glyph_rel_top = -(8 << 16);
                int ctrl_glyph_rel_bot = 8 << 16;
                measure_glyph_y_bounds(gob, ctrl_glyph_rel_top, ctrl_glyph_rel_bot);
                const auto row_ink_center_y = [&](int y_fp, int scale10) {
                    const int scale_fp = (scale10 * 0x10000) / 10;
                    const int y_scale_fp = clipped_y_scale_fp(y_fp, scale_fp);
                    const int origin_y = static_cast<int>(
                        static_cast<unsigned>((y_fp - gLevelM1PlayLevelStateFlagSlot3) + 0x8000) & ~0xffffu);
                    const int top = origin_y +
                                    static_cast<int>((static_cast<std::int64_t>(ctrl_glyph_rel_top) * y_scale_fp) >> 16);
                    const int bot = origin_y +
                                    static_cast<int>((static_cast<std::int64_t>(ctrl_glyph_rel_bot) * y_scale_fp) >> 16);
                    return (top + bot) / 2;
                };

                const auto draw_mini_slider = [&](int y_fp, bool selected, int pct, int right_px, int squish_fp) {
                    constexpr int kBarW = 72 << 16;
                    const int bar_h = static_cast<int>((static_cast<std::int64_t>(10 << 16) * squish_fp) >> 16);
                    if (bar_h < (2 << 16))
                        return;
                    const int bar_x = ((right_px - 72) << 16) - gLevelM1PlayLevelStateFlag;
                    const int center_y = row_ink_center_y(y_fp, kCtrlRowScale10);
                    const int bar_y = center_y - bar_h / 2;
                    draw_tab_rect(bar_x, bar_y, kBarW, bar_h,
                                  static_cast<unsigned int>(gMenuHelpBoxTextOriginX),
                                  static_cast<unsigned int>(gMenuHelpBoxTextOriginY));
                    constexpr int kInset = 2 << 16;
                    const int fill_w = static_cast<int>((static_cast<std::int64_t>(kBarW - kInset * 2) * pct) / 100);
                    const int fill_h = bar_h - kInset * 2;
                    if (fill_w > 0 && fill_h > 0) {
                        const unsigned int col = selected ? 0x0000e820u : 0x00008818u;
                        draw_tab_rect(bar_x + kInset, bar_y + kInset, fill_w, fill_h, col, 0x1f001f00u);
                    }
                };

                for (int idx = 0; idx < row_count; ++idx) {
                    const int row_y = kCtrlFirstRowY + idx * kCtrlRowStepFp - g_controls_scroll_y_fp;
                    if (row_y <= kCtrlClipMinFp || row_y >= kCtrlClipMaxFp)
                        continue;
                    const int row_squish_fp = clipped_y_scale_fp(row_y, 0x10000);
                    if (row_squish_fp <= 0)
                        continue;
                    const bool row_sel = (g_options_cursor == idx && g_controls_modal == kControlsModalNone);
                    const ControlsRowDef &row = rows[idx];

                    switch (row.kind) {
                    case kCtrlItemAction: {
                        const bool label_wave = row_sel && !g_controls_chip_editing;
                        draw_text(gob, kLeftMarginFp, row_y, kCtrlRowScale10, label_wave,
                                  gex_input_action_name(row.action), true);

                        const uint32_t *slots = (device == GEX_INPUT_DEVICE_CONTROLLER) ? bindings->pad[row.action]
                                                                                        : bindings->kb[row.action];
                        const int bind_count = gex_input_bindings_count(bindings, device, row.action);
                        const bool show_add = row_sel && g_controls_chip_editing && bind_count < GEX_BIND_MAX_SLOTS;
                        const int chip_count = bind_count + (show_add ? 1 : 0);

                        if (chip_count == 0) {
                            draw_right_text(gob, kRightEdgeFp, row_y + (1 << 16), kCtrlChipScale10, row_sel, "None",
                                            true);
                        } else {
                            int cursor_x = kRightEdgeFp;
                            constexpr int kChipPadFp = 4 << 16;
                            constexpr int kChipGapFp = 4 << 16;
                            const int chip_adv = scaled_advance_fp(kCtrlChipScale10);
                            const int chip_text_y = row_y + (1 << 16);
                            const int chip_squish_fp = clipped_y_scale_fp(chip_text_y, 0x10000);
                            const int chip_scale_fp = (kCtrlChipScale10 * 0x10000) / 10;
                            const int chip_y_scale_fp = clipped_y_scale_fp(chip_text_y, chip_scale_fp);
                            int glyph_rel_top = -(8 << 16);
                            int glyph_rel_bot = 8 << 16;
                            measure_glyph_y_bounds(gob, glyph_rel_top, glyph_rel_bot);
                            const int chip_origin_y = static_cast<int>(
                                static_cast<unsigned>((chip_text_y - gLevelM1PlayLevelStateFlagSlot3) + 0x8000) &
                                ~0xffffu);
                            const int glyph_top =
                                chip_origin_y +
                                static_cast<int>((static_cast<std::int64_t>(glyph_rel_top) * chip_y_scale_fp) >> 16);
                            const int glyph_bot =
                                chip_origin_y +
                                static_cast<int>((static_cast<std::int64_t>(glyph_rel_bot) * chip_y_scale_fp) >> 16);
                            const int pad_y =
                                static_cast<int>((static_cast<std::int64_t>(2 << 16) * chip_squish_fp) >> 16);
                            const int box_y = glyph_top - pad_y;
                            const int box_h = (glyph_bot - glyph_top) + pad_y * 2;
                            for (int c = chip_count - 1; c >= 0; --c) {
                                const char *chip_txt = (c < bind_count) ? controls_code_name(device, slots[c]) : "+";
                                const int tw = measure_text_fp(chip_txt, kCtrlChipScale10, kCtrlChipExtraGapFp);
                                const int box_w = tw + kChipPadFp * 2;
                                const int box_x = cursor_x - box_w;
                                const bool chip_sel = row_sel && g_controls_chip_editing && g_controls_chip_cursor == c;

                                const int rx = box_x - gLevelM1PlayLevelStateFlag;
                                const unsigned int bg_col = chip_sel ? 0x00008818u
                                                                     : static_cast<unsigned int>(gMenuHelpBoxTextOriginX);
                                const unsigned int fg_col = chip_sel ? 0x1f001f00u
                                                                     : static_cast<unsigned int>(gMenuHelpBoxTextOriginY);
                                if (box_h >= (2 << 16)) {
                                    draw_tab_rect(rx, box_y, box_w, box_h, bg_col, fg_col);
                                    if (chip_sel) {
                                        draw_tab_rect(rx, box_y + box_h - (2 << 16), box_w, 2 << 16, 0x0000e820u,
                                                      0x1f001f00u);
                                    }
                                }
                                draw_text(gob, box_x + kChipPadFp + chip_adv / 2, chip_text_y, kCtrlChipScale10,
                                          chip_sel, chip_txt, true, kCtrlChipExtraGapFp);
                                cursor_x = box_x - kChipGapFp;
                            }
                        }
                        break;
                    }
                    case kCtrlItemPreset: {
                        const int preset = gex_input_bindings_detect_controller_preset(bindings, controls_profile());
                        draw_text(gob, kLeftMarginFp, row_y, kCtrlRowScale10, row_sel, "Preset", true);
                        draw_right_text(gob, kRightEdgeFp, row_y, kCtrlRowScale10, row_sel,
                                        gex_input_pad_preset_name(preset), true);
                        break;
                    }
                    case kCtrlItemDeadzone: {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "%d", bindings->pad_deadzone);
                        draw_text(gob, kLeftMarginFp, row_y, kCtrlRowScale10, row_sel, "Deadzone", true);
                        draw_mini_slider(row_y, row_sel, bindings->pad_deadzone, 244, row_squish_fp);
                        draw_right_text(gob, 286 << 16, row_y + (1 << 16), kCtrlChipScale10, row_sel, buf, true);

                        // Live analog stick dot-in-box preview (14x14, squished with scroll)
                        const int box_h =
                            static_cast<int>((static_cast<std::int64_t>(14 << 16) * row_squish_fp) >> 16);
                        if (box_h >= (4 << 16)) {
                            const int sx_box = (292 << 16) - gLevelM1PlayLevelStateFlag;
                            const int center_y = row_ink_center_y(row_y, kCtrlRowScale10);
                            const int sy_box = center_y - box_h / 2;
                            draw_tab_rect(sx_box, sy_box, 14 << 16, box_h,
                                          static_cast<unsigned int>(gMenuHelpBoxTextOriginX),
                                          static_cast<unsigned int>(gMenuHelpBoxTextOriginY));
                            int lx = 0, ly = 0;
                            gex_input_get_live_stick(&lx, &ly);
                            if (gex_input_controller_profile() != controls_profile())
                                lx = ly = 0;
                            const int dz_px = std::max(2, (bindings->pad_deadzone * 12) / 100);
                            const int dz_h =
                                static_cast<int>((static_cast<std::int64_t>(dz_px << 16) * row_squish_fp) >> 16);
                            if (dz_h > 0) {
                                draw_tab_rect(sx_box + ((7 - dz_px / 2) << 16), sy_box + (box_h - dz_h) / 2,
                                              dz_px << 16, dz_h, 0x00004410u, 0x1f001f00u);
                            }
                            const int dot_dx = std::clamp((lx * 5) / 32767, -5, 5);
                            const int dot_dy_fp = static_cast<int>(
                                (static_cast<std::int64_t>(std::clamp((ly * 5) / 32767, -5, 5) << 16) * row_squish_fp) >>
                                16);
                            draw_tab_rect(sx_box + ((6 + dot_dx) << 16),
                                          sy_box + box_h / 2 + dot_dy_fp - (1 << 16), 2 << 16, 2 << 16,
                                          0x0000e820u, 0x1f001f00u);
                        }
                        break;
                    }
                    case kCtrlItemStickDpad:
                        draw_text(gob, kLeftMarginFp, row_y, kCtrlRowScale10, row_sel, "Stick DPad", true);
                        draw_right_text(gob, kRightEdgeFp, row_y, kCtrlRowScale10, row_sel,
                                        on_off_label(bindings->pad_stick_as_dpad), true);
                        break;
                    case kCtrlItemTrigger: {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "%d", bindings->pad_trigger_threshold);
                        draw_text(gob, kLeftMarginFp, row_y, kCtrlRowScale10, row_sel, "Trigger", true);
                        draw_mini_slider(row_y, row_sel, bindings->pad_trigger_threshold, 262, row_squish_fp);
                        draw_right_text(gob, kRightEdgeFp, row_y + (1 << 16), kCtrlChipScale10, row_sel, buf, true);
                        break;
                    }
                    case kCtrlItemPauseDisconnect:
                        draw_text(gob, kLeftMarginFp, row_y, kCtrlRowScale10, row_sel, "Pause on disconnect", true,
                                  kCtrlChipExtraGapFp);
                        draw_right_text(gob, kRightEdgeFp, row_y, kCtrlRowScale10, row_sel,
                                        on_off_label(s->pause_on_controller_disconnect), true);
                        break;
                    case kCtrlItemReset:
                        draw_centered_text(gob, row_y, kCtrlRowScale10, row_sel, "Reset defaults", true);
                        break;
                    }
                }

                if (g_controls_scroll_y_fp < max_scroll * kCtrlRowStepFp - (1 << 15))
                    draw_scroll_arrow(172 + kCtrlYShiftPx, false, tab_alpha);

                // Footer: transient status or chip-edit hint
                if (g_controls_status_frames > 0 && g_controls_status_msg[0] != '\0') {
                    draw_centered_text(gob, kCtrlFooterY, kCtrlChipScale10, true, g_controls_status_msg);
                } else if (g_controls_chip_editing) {
#if defined(GEX_WII) || defined(GEX_GAMECUBE) || defined(GEX_WIIU)
                    char hint[64];
                    const int profile = gex_input_controller_profile();
                    const auto *active = gex_settings_controller_bindings(profile);
                    std::snprintf(hint, sizeof(hint), "%s:Bind  %s:Clear",
                                  controls_code_name(device, active->pad[GEX_BIND_MENU_CONFIRM][0], profile),
                                  controls_code_name(device,
                                                     profile == GEX_CONTROLLER_WII_NUNCHUK ? GEX_PAD_LT : GEX_PAD_WEST,
                                                     profile));
#else
                    const char *hint =
                        (device == GEX_INPUT_DEVICE_CONTROLLER) ? "A:Bind  X:Clear" : "Enter:Bind Del:Clear";
#endif
                    draw_centered_text(gob, kCtrlFooterY, kCtrlChipScale10, false, hint);
                }
            }

            gGraphicsTexturedQuadAlpha = saved_quad_alpha;
        }

        draw_centered_text(gob, kCtrlBackY, kSubItemScale10,
                           g_options_cursor == back_row && g_controls_modal == kControlsModalNone, "Back");

        const int device = controls_controller_tab() ? GEX_INPUT_DEVICE_CONTROLLER : GEX_INPUT_DEVICE_KEYBOARD;
        // Modal overlays (Capture / Overlap confirmation)
        if (g_controls_modal == kControlsModalCapture) {
            const int mx = (42 << 16) - gLevelM1PlayLevelStateFlag;
            const int my = (74 << 16) - gLevelM1PlayLevelStateFlagSlot3;
            GFX_DrawRectHelper(mx, my, 236 << 16, 76 << 16,
                               static_cast<unsigned int>(gMenuHelpBoxTextOriginX),
                               static_cast<unsigned int>(gMenuHelpBoxTextOriginY));
            GFX_DrawRectHelper(mx, my, 236 << 16, 2 << 16, 0x0000e820u, 0x1f001f00u);
            GFX_DrawRectHelper(mx, my + (74 << 16), 236 << 16, 2 << 16, 0x0000e820u, 0x1f001f00u);

            char title_buf[32];
            std::snprintf(title_buf, sizeof(title_buf), "Bind %s", gex_input_action_name(g_controls_pending_action));
            draw_centered_text(gob, 86 << 16, kSubItemScale10, false, title_buf);

            const char *prompt =
                (device == GEX_INPUT_DEVICE_CONTROLLER) ? "Press button..." : "Press key...";
            draw_centered_text(gob, 110 << 16, kCtrlRowScale10, true, prompt);

            const int fps = s->framerate_60 ? 60 : 30;
            const int secs = std::max(1, (g_controls_capture_frames + fps - 1) / fps);
            char timer_buf[16];
            std::snprintf(timer_buf, sizeof(timer_buf), "Cancel in %ds", secs);
            draw_centered_text(gob, 130 << 16, kCtrlChipScale10, false, timer_buf);
        } else if (g_controls_modal == kControlsModalOverlap) {
            const int mx = (30 << 16) - gLevelM1PlayLevelStateFlag;
            const int my = (66 << 16) - gLevelM1PlayLevelStateFlagSlot3;
            GFX_DrawRectHelper(mx, my, 260 << 16, 94 << 16,
                               static_cast<unsigned int>(gMenuHelpBoxTextOriginX),
                               static_cast<unsigned int>(gMenuHelpBoxTextOriginY));
            GFX_DrawRectHelper(mx, my, 260 << 16, 2 << 16, 0x0000e820u, 0x1f001f00u);
            GFX_DrawRectHelper(mx, my + (92 << 16), 260 << 16, 2 << 16, 0x0000e820u, 0x1f001f00u);

            char line1[32];
            std::snprintf(line1, sizeof(line1), "%s is bound to", controls_code_name(device, g_controls_pending_code));
            draw_centered_text(gob, 78 << 16, kCtrlChipScale10, false, line1);
            draw_centered_text(gob, 96 << 16, kSubItemScale10, false,
                               gex_input_action_name(g_controls_conflict_action));

            static const char *const kChoices[3] = {"Swap", "Replace", "Allow"};
            for (int c = 0; c < 3; ++c) {
                const int cx = (72 + c * 88) << 16;
                const int cw = measure_text_fp(kChoices[c], kCtrlRowScale10);
                draw_text(gob, cx - cw / 2, 126 << 16, kCtrlRowScale10, g_controls_overlap_cursor == c, kChoices[c]);
            }
            draw_centered_text(gob, 144 << 16, kCtrlChipScale10, false, "Back to cancel");
        }
        return;
    }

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
        draw_centered_text(gob, kTitleY, kTitleScale10, false, "Misc.");

#ifdef GEX_GAMECUBE
        constexpr int row_y[] = {80, 118};
#else
        constexpr int row_y[] = {56, 94, 118, 156};
        draw_option_row(gob, row_y[0] << 16, g_options_cursor == 0, "Company\nlogos", on_off_label(s->company_logos));
        draw_option_row(gob, row_y[1] << 16, g_options_cursor == 1, "Intro", on_off_label(s->intro));
#endif
        draw_option_row(gob, row_y[2 - kGameplayFirstOption] << 16, g_options_cursor == 2 - kGameplayFirstOption,
                        "Hints in\nlevels", on_off_label(s->hints_in_levels));
        draw_option_row(gob, row_y[3 - kGameplayFirstOption] << 16, g_options_cursor == 3 - kGameplayFirstOption,
                        "Hints on\nlevel map", on_off_label(s->hints_on_level_map));

        const int back_row = item_count_for_page(kPageGameplay) - 1;
        draw_centered_text(gob, kBackY, kSubItemScale10, g_options_cursor == back_row, "Back");
    }
}

} // namespace

void gex::menu::centered_text(GXObject *font, int center, int y, int scale, bool selected, const char *label) {
    const int width = font ? std::max(0, measure_text_fp(label, scale) - (scaled_advance_fp(scale) + kExtraGapFp))
                           : TXT_PixelLength(const_cast<char *>(label));
    draw_text(font, center - width / 2, y, scale, selected, label);
}

void gex::menu::centered_text(GXObject *font, int center, int y, int scale, TextWave wave, const char *label) {
    const int width = font ? std::max(0, measure_text_fp(label, scale) - (scaled_advance_fp(scale) + kExtraGapFp))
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
    reset_controls_ui_state(false);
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
    step_controls_transitions();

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
