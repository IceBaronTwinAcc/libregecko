#include "gex/game/save.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/input_record.h"
#include "gex/platform/renderer.h"
#include "save_menu_art.h"

#include <cstdio>
#include <cstring>

extern "C" {
extern volatile int gGameMainLoopState;
extern int gMenuHelpBoxTextOriginX;
extern int gMenuHelpBoxTextOriginY;

void graphics_prepare_background_packets(int);
void graphics_step_color_transition(void);
void graphics_request_redraw(int);
int CEL_PresentInterpolatedHalfStep(void);
void CEL_DrawCels(int);
int UpdateTimer(void);
void input_pump_while_game_frozen(void);
void GXINP_ReadPads(void);
void GFX_Fade(int, int, int, int, int, int, int);
void pal_wait_for_fade(void);
void GFX_DrawRectHelper(int, int, int, int, unsigned int, unsigned int);
int TXT_PixelLength(char *);
void TXT_DrawPrintFP(int, int, const char *, ...);
}

namespace {

constexpr int kWidth = gex::save_art::kWidth;
constexpr int kHeight = gex::save_art::kHeight;

constexpr std::uint32_t rgb32(unsigned r, unsigned g, unsigned b) {
    return ((r & 0xFFu) << 16) | ((g & 0xFFu) << 8) | (b & 0xFFu);
}

void fill_base(std::uint32_t *fb) {
    const std::uint8_t *src = gex::save_art::kBaseRgb;
    for (int i = 0; i < kWidth * kHeight; ++i) {
        fb[i] = rgb32(src[0], src[1], src[2]);
        src += 3;
    }
}

void blit_patch(std::uint32_t *fb, const gex::save_art::Patch &patch) {
    const std::uint8_t *src = patch.rgb;
    for (int row = 0; row < patch.h; ++row) {
        const int dy = patch.y + row;
        if (dy < 0 || dy >= kHeight) {
            src += patch.w * 3;
            continue;
        }
        std::uint32_t *dst = fb + dy * kWidth + patch.x;
        for (int col = 0; col < patch.w; ++col) {
            dst[col] = rgb32(src[0], src[1], src[2]);
            src += 3;
        }
    }
}

void draw_ui_banner(const char *text) {
    char buf[96]{};
    std::snprintf(buf, sizeof(buf), "%s", text);
    const int text_w_fp = TXT_PixelLength(buf);
    const int pad_x = 12;
    const int box_w_fp = text_w_fp + (pad_x * 2 << 16);
    const int box_h_fp = 18 << 16;
    const int box_x_fp = ((kWidth << 16) - box_w_fp) >> 1;
    const int box_y_fp = 212 << 16;
    GFX_DrawRectHelper(box_x_fp, box_y_fp, box_w_fp, box_h_fp, static_cast<unsigned int>(gMenuHelpBoxTextOriginX),
                       static_cast<unsigned int>(gMenuHelpBoxTextOriginY));
    const int text_x_fp = ((kWidth << 16) - text_w_fp) >> 1;
    TXT_DrawPrintFP(text_x_fp, box_y_fp + (5 << 16), "%s", buf);
}

void draw_deck_level_counts(const GexSaveSlotSummary summaries[GEX_SAVE_SLOT_COUNT]) {
    /* Coordinates of the blank tape-label digit box on each of the 3 decks (320x240). */
    static constexpr int kDigitX[GEX_SAVE_SLOT_COUNT] = {134, 133, 133};
    static constexpr int kDigitY[GEX_SAVE_SLOT_COUNT] = {55, 98, 136};

    for (int i = 0; i < GEX_SAVE_SLOT_COUNT; ++i) {
        const int count = summaries[i].occupied ? summaries[i].levels_cleared : 0;
        TXT_DrawPrintFP(kDigitX[i] << 16, kDigitY[i] << 16, "%d", count);
    }
}

enum class MenuMode { Normal, ConfirmErase, SelectCopyTarget };

} // namespace

extern "C" int gex_save_menu_run(void) {
    gex_save_init();
    gex_save_reload();

    static std::uint32_t fb[kWidth * kHeight];

    /* Start focused on PLAY of the last used deck. */
    int row = gex_save_get_last_slot();
    if (row < 0 || row >= GEX_SAVE_SLOT_COUNT)
        row = 0;
    int col = 0; /* 0=PLAY, 1=ERASE, 2=COPY */
    MenuMode mode = MenuMode::Normal;
    int copy_src = 0;
    int copy_dst = 1;
    char status_msg[64]{};
    int status_timer = 0;

    /* Discard any half-built title frame before taking over the UI loop. */
    CEL_DrawCels(0);
    gInputCharacterCode = 0;

    /* Fade in from black using Gex's native transition fade (matches title/level fades). */
    GFX_Fade(8, 0, 255, 0, 255, 0, 255);

    unsigned frame_count = 0;
    int result = -1;
    bool done = false;
    int prev_row = -1;
    int prev_col = -1;
    MenuMode prev_mode = MenuMode::Normal;
    int prev_copy_src = -1;
    int prev_copy_dst = -1;
    bool prev_blink = false;
    bool backdrop_initialized = false;

    while (!done) {
        if (gGameMainLoopState == 2) {
            gex_renderer_clear_rgb32_backdrop();
            CEL_DrawCels(0);
            return -1;
        }

        GexSaveSlotSummary summaries[GEX_SAVE_SLOT_COUNT]{};
        for (int i = 0; i < GEX_SAVE_SLOT_COUNT; ++i)
            gex_save_get_slot_summary(i, &summaries[i]);

        const bool blink_on = ((frame_count / 10u) & 1u) == 0u;
        const bool dirty = !backdrop_initialized || row != prev_row || col != prev_col || mode != prev_mode ||
                           copy_src != prev_copy_src || copy_dst != prev_copy_dst ||
                           ((mode == MenuMode::ConfirmErase || mode == MenuMode::SelectCopyTarget) &&
                            blink_on != prev_blink);

        if (dirty) {
            fill_base(fb);
            if (mode == MenuMode::SelectCopyTarget) {
                blit_patch(fb, gex::save_art::kLedPatches[copy_src]);
                blit_patch(fb, gex::save_art::kButtonPatches[copy_src * 3 + 2]);
                if (blink_on) {
                    blit_patch(fb, gex::save_art::kLedPatches[copy_dst]);
                    blit_patch(fb, gex::save_art::kButtonPatches[copy_dst * 3 + 0]);
                }
            } else {
                if (row >= 0 && row < GEX_SAVE_SLOT_COUNT) {
                    blit_patch(fb, gex::save_art::kLedPatches[row]);
                    const bool show_btn = (mode != MenuMode::ConfirmErase) || blink_on;
                    if (show_btn)
                        blit_patch(fb, gex::save_art::kButtonPatches[row * 3 + col]);
                } else {
                    blit_patch(fb, gex::save_art::kButtonPatches[9]); /* POWER / EXIT */
                }
            }
            prev_row = row;
            prev_col = col;
            prev_mode = mode;
            prev_copy_src = copy_src;
            prev_copy_dst = copy_dst;
            prev_blink = blink_on;
            backdrop_initialized = true;
        }

        /* Render through Gex's standard UI frame pipeline. */
        graphics_prepare_background_packets(0);
        gex_renderer_draw_rgb32_backdrop(fb, kWidth, kHeight, dirty);
        draw_deck_level_counts(summaries);

        if (mode == MenuMode::ConfirmErase) {
            char prompt[48]{};
            std::snprintf(prompt, sizeof(prompt), "ERASE DECK %d?", row + 1);
            draw_ui_banner(prompt);
        } else if (mode == MenuMode::SelectCopyTarget) {
            char prompt[64]{};
            std::snprintf(prompt, sizeof(prompt), "COPY DECK %d TO DECK %d?", copy_src + 1, copy_dst + 1);
            draw_ui_banner(prompt);
        } else if (status_timer > 0) {
            draw_ui_banner(status_msg);
        } else if (!gex_platform_save_available()) {
            draw_ui_banner("NO VMU DETECTED - SAVES DISABLED");
        }

        graphics_step_color_transition();
        CEL_PresentInterpolatedHalfStep();
        const int running = UpdateTimer() | gGraphicsRedrawRequested;
        CEL_DrawCels(running);
        graphics_request_redraw(running);

        /* Headless / null backends cannot present RGB32 frames: pick last slot immediately. */
        if (!gex_renderer_last_present_ok()) {
            gex_renderer_clear_rgb32_backdrop();
            CEL_DrawCels(0);
            return row < GEX_SAVE_SLOT_COUNT ? row : 0;
        }

        if (status_timer > 0)
            --status_timer;

        input_pump_while_game_frozen();
        GXINP_ReadPads();

        /* Ignore input on frame 0 so the title screen's START press doesn't immediately fire. */
        if (frame_count == 0) {
            gInputCharacterCode = 0;
            ++frame_count;
            continue;
        }

        const auto &just_on = reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padJustOnButtons;
        const int ch = gInputCharacterCode;
        gInputCharacterCode = 0;

        const bool up = just_on.buttonUp != 0 || ch == 0x26;
        const bool down = just_on.buttonDown != 0 || ch == 0x28;
        const bool left = just_on.buttonLeft != 0 || ch == 0x25;
        const bool right = just_on.buttonRight != 0 || ch == 0x27;
        const bool confirm = just_on.buttonB != 0 || just_on.buttonStart != 0 || ch == 0x0d;
        const bool cancel = just_on.buttonC != 0 || ch == 0x1b;

        if (mode == MenuMode::Normal) {
            if (up) {
                row = (row + 3) % 4;
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else if (down) {
                row = (row + 1) % 4;
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else if (left && row < GEX_SAVE_SLOT_COUNT) {
                col = (col + 2) % 3;
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else if (right && row < GEX_SAVE_SLOT_COUNT) {
                col = (col + 1) % 3;
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else if (cancel) {
                SND_PlaySoundNoPosition(0x44, 0xff);
                result = -1;
                done = true;
            } else if (confirm) {
                SND_PlaySoundNoPosition(0x44, 0xff);
                if (row == 3) {
                    result = -1; /* POWER / EXIT */
                    done = true;
                } else if (col == 0) {
                    result = row; /* PLAY Deck 1..3 */
                    done = true;
                } else if (col == 1) {
                    if (summaries[row].occupied) {
                        mode = MenuMode::ConfirmErase;
                    } else {
                        std::snprintf(status_msg, sizeof(status_msg), "DECK %d IS ALREADY EMPTY", row + 1);
                        status_timer = 90;
                    }
                } else if (col == 2) {
                    if (summaries[row].occupied) {
                        copy_src = row;
                        copy_dst = (row + 1) % GEX_SAVE_SLOT_COUNT;
                        mode = MenuMode::SelectCopyTarget;
                    } else {
                        std::snprintf(status_msg, sizeof(status_msg), "DECK %d IS EMPTY", row + 1);
                        status_timer = 90;
                    }
                }
            }
        } else if (mode == MenuMode::ConfirmErase) {
            if (cancel) {
                SND_PlaySoundNoPosition(0x45, 0xff);
                mode = MenuMode::Normal;
            } else if (confirm) {
                SND_PlaySoundNoPosition(0x44, 0xff);
                if (gex_save_erase_slot(row))
                    std::snprintf(status_msg, sizeof(status_msg), "DECK %d ERASED", row + 1);
                else
                    std::snprintf(status_msg, sizeof(status_msg), "ERASE FAILED");
                status_timer = 90;
                mode = MenuMode::Normal;
            }
        } else if (mode == MenuMode::SelectCopyTarget) {
            if (up || down || left || right) {
                do {
                    copy_dst = (copy_dst + (up || left ? 2 : 1)) % GEX_SAVE_SLOT_COUNT;
                } while (copy_dst == copy_src);
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else if (cancel) {
                SND_PlaySoundNoPosition(0x45, 0xff);
                mode = MenuMode::Normal;
            } else if (confirm) {
                SND_PlaySoundNoPosition(0x44, 0xff);
                if (gex_save_copy_slot(copy_src, copy_dst))
                    std::snprintf(status_msg, sizeof(status_msg), "COPIED DECK %d TO DECK %d", copy_src + 1,
                                  copy_dst + 1);
                else
                    std::snprintf(status_msg, sizeof(status_msg), "COPY FAILED");
                status_timer = 90;
                mode = MenuMode::Normal;
            }
        }

        ++frame_count;
    }

    /* Fade out to black using Gex's native transition fade (matches title/level fades). */
    GFX_Fade(10, 0, 0, 0, 0, 0, 0);
    pal_wait_for_fade();
    gex_renderer_clear_rgb32_backdrop();
    CEL_DrawCels(0);
    return result;
}
