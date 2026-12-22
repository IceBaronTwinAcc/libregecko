#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/perf_overlay.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/object.h"
#include "gex/game/pause_menu.h"
#include "gex/game/settings.h"
#include "gex/platform/input.h"
#include "gex/platform/renderer.h"
#include "gex/platform/timer.h"
#include "menu_text.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <tuple>
#include <vector>

extern "C" {
extern volatile int gGameMainLoopState;
extern int gTimerCurrentFrameCount;
void CEL_DrawCels(int);
void graphics_request_redraw(int);
void graphics_terminate_draw_lists();
void GFX_Fade(int duration, int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax);
void graphics_reset_neutral_modulation();
void graphics_step_color_transition();
void menu_advance_text_wave_phase(int);
int UpdateTimer();
}

namespace {
using gex::menu::PauseResult;

struct Glyph {
    GXObFrame frame{};
    std::vector<GlobExtra> extras;
    std::vector<GlobExtra *> parts;
};

struct PauseFont {
    GXObject object{};
    Glob glob{};
    GXObFrame **group{};
    std::vector<Glyph> glyphs;
    std::vector<GXObFrame *> frames;
    std::vector<std::unique_ptr<unsigned char[]>> sectors;
};

std::unique_ptr<PauseFont> font;
bool active;

gex::menu::Keys poll_keys(gex::InputFrame &previous) {
    gex::InputFrame frame{};
    gex_read_actions(&frame, true);
    const auto pressed = frame.secondary & ~previous.secondary;
    const auto primary_pressed = frame.primary & ~previous.primary;
    previous = frame;
    if (!frame.focused)
        return {};
    using gex::Action;
    using gex::MenuDirection;
    return {frame.direction == MenuDirection::Up || frame.character == 0x26 || (pressed & action(Action::Up)) != 0,
            frame.direction == MenuDirection::Down || frame.character == 0x28 || (pressed & action(Action::Down)) != 0,
            frame.direction == MenuDirection::Left || frame.character == 0x25 || (pressed & action(Action::Left)) != 0,
            frame.direction == MenuDirection::Right || frame.character == 0x27 ||
                (pressed & action(Action::Right)) != 0,
            frame.character == '\r' || frame.character == ' ' || ((pressed | primary_pressed) & action(Action::Jump)),
            frame.character == 0x1b || frame.character == '\b' ||
                ((pressed | primary_pressed) & action(Action::Lash)) != 0};
}

constexpr int pause_item_scale = 7;

void text(GXObject *glyphs, int x, int y, const char *label, bool selected = false) {
    gex::menu::centered_text(glyphs, x << 16, y << 16, pause_item_scale, selected, label);
}
} // namespace

gex::menu::ExitChoice gex::menu::ExitConfirmation::update(Keys keys) {
    if (keys.cancel || (keys.confirm && !exit_selected)) {
        SND_PlaySoundNoPosition(0x44, 0xff);
        return ExitChoice::Cancel;
    }
    if (keys.confirm)
        return ExitChoice::Exit;

    bool select_exit = exit_selected;
    if (keys.left || keys.right)
        select_exit = keys.right && !keys.left;
    else if (keys.up || keys.down)
        select_exit = !exit_selected;
    if (select_exit != exit_selected) {
        exit_selected = select_exit;
        SND_PlaySoundNoPosition(0x45, 0xff);
    }
    return ExitChoice::Pending;
}

void gex::menu::ExitConfirmation::draw(GXObject *font, const char *message) const {
    if (message) {
        text(font, 160, 92, message);
    } else {
        text(font, 160, 80, "Unsaved progress");
        text(font, 160, 104, "will be lost.");
    }
    text(font, 100, 160, "Cancel", !exit_selected);
    text(font, 220, 160, "Exit", exit_selected);
}

extern "C" int gex_pause_menu_active() {
    return active;
}

void gex::menu::cache_pause_font(GXObject &title_font) {
    if (font)
        return;
    auto *source = static_cast<Glob *>(title_font.load_data());
    const int group = title_font.gob_currentFrameGroup;
    if (!source || group < 0 || static_cast<std::size_t>(group) >= source->group_count)
        return;

    auto copy = std::make_unique<PauseFont>();
    for (auto **sector = source->sectors; *sector; ++sector)
        copy->sectors.emplace_back();
    // Keep only archive blocks referenced by the font's drawing data, not the title level.
    const auto keep = [&](unsigned char *ptr) -> unsigned char * {
        if (!ptr)
            return nullptr;
        const auto address = reinterpret_cast<std::uintptr_t>(ptr);
        for (std::size_t i = 0; i < copy->sectors.size(); ++i) {
            const auto base = reinterpret_cast<std::uintptr_t>(source->sectors[i]);
            if (address < base || address - base >= gex::retail_block_bytes)
                continue;
            auto &sector = copy->sectors[i];
            if (!sector) {
                sector = std::make_unique<unsigned char[]>(gex::retail_block_bytes);
                std::memcpy(sector.get(), source->sectors[i], gex::retail_block_bytes);
            }
            return sector.get() + (address - base);
        }
        return nullptr;
    };

    const auto count = source->frame_counts[group];
    copy->glyphs.resize(count);
    copy->frames.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
        const GXObFrame *frame = source->gxlob_anims[group][i];
        if (!frame)
            continue;
        auto &glyph = copy->glyphs[i];
        for (auto **part = frame->extras; part && *part; ++part) {
            auto extra = **part;
            extra.image = keep(extra.image);
            extra.palette = keep(extra.palette);
            if (!extra.image || (extra.image[16] & 0x40) || ((*part)->palette && !extra.palette)) {
                std::fputs("Unable to retain title font for the pause menu\n", stderr);
                return;
            }
            // The archive data can contain live cache indices written by the title screen.
            gex::write_archive_half(extra.image + 18, 0xffffu);
            if (extra.palette)
                gex::write_archive_half(extra.palette - 2, 0xffffu);
            glyph.extras.push_back(extra);
        }
        for (auto &extra : glyph.extras)
            glyph.parts.push_back(&extra);
        glyph.parts.push_back(nullptr);
        glyph.frame.extras = glyph.parts.data();
        copy->frames[i] = &glyph.frame;
    }
    copy->group = copy->frames.data();
    copy->glob.gxlob_anims = &copy->group;
    copy->object.set_load_data(&copy->glob);
    copy->object.gob_type = title_font.gob_type;
    font = std::move(copy);
}

void gex::menu::release_pause_font() {
    font.reset();
}

PauseResult gex::menu::run_pause_menu() {
    constexpr const char *labels[]{"Resume", "Options", "Exit to Title", "Exit Game"};
    constexpr int fade_ticks = 8;
    constexpr unsigned heading_period = 213 * 256;
    enum class Page { Root, Options, Confirm, Resume, Leave };
    auto page = Page::Root;
    auto next_page = page;
    int menu_mix = 0;
    unsigned heading_phase_units = 0;
    unsigned pace_phase = 0;
    int row = 0;
    ExitConfirmation confirmation;
    auto result = PauseResult::Resume;
    auto *glyphs = font ? &font->object : nullptr;

    auto state =
        std::tie(gLevelM1PlayLevelStateFlag, gLevelM1PlayLevelStateFlagSlot3, gRenderCameraOffsetX, gGraphicsRenderMode,
                 gGraphicsViewportWidth, gMenuMainTextWavePhase);
    auto fade_state =
        std::tie(gObjectPalWaitFadeStateFlag, gGraphicsGraphicsResolveSpriteModulationColorStateFlag, gPaletteFadeInitialRed,
                 gPaletteFadeInitialGreen, gPaletteFadeInitialBlue, gPaletteFadeCurrentRed, gPaletteFadeCurrentGreen,
                 gPaletteFadeCurrentBlue, gFadeTargetRedFixed, gFadeTargetGreenFixed, gFadeTargetBlueFixed,
                 gFadeStepRedFixed, gFadeStepGreenFixed, gFadeStepBlueFixed);
    const auto saved = std::apply([](auto... values) { return std::make_tuple(values...); }, state);
    const auto saved_fade = std::apply([](auto... values) { return std::make_tuple(values...); }, fade_state);
    const auto fade_to = [](int max) { GFX_Fade(fade_ticks, 0, max, 0, max, 0, max); };
    const auto transition_to = [&](Page destination) {
        next_page = destination;
        if (destination == Page::Resume) {
            gex_music_set_pause_fade(0, 1);
            gMusicPlaybackPaused = 0;
        } else {
            fade_to(0);
        }
    };
    const auto update_music_fade = [&](int half_step) {
        if (next_page == Page::Leave)
            return;
        if (next_page == Page::Resume) {
            int mix2 = menu_mix * 2 - half_step;
            if (mix2 < 0)
                mix2 = 0;
            const int gain = (fade_ticks * 2 - mix2) * 256 / (fade_ticks * 2);
            gex_music_set_pause_fade(gain, gain < 256);
        } else if (menu_mix < fade_ticks) {
            const int mix2 = menu_mix * 2 + half_step;
            const int gain = (fade_ticks * 2 - mix2) * 256 / (fade_ticks * 2);
            gex_music_set_pause_fade(gain, gain > 0);
        } else {
            gex_music_set_pause_fade(0, 0);
        }
    };
    gex_music_set_pause_fade(256, 1);
    gex_renderer_capture_pause_backdrop();
    gLevelM1PlayLevelStateFlag = gLevelM1PlayLevelStateFlagSlot3 = 0;
    gGraphicsRedrawRequested = 0;
    gObjectPalWaitFadeStateFlag = 0;
    graphics_reset_neutral_modulation();
    graphics_terminate_draw_lists();
    active = true;
    gex::InputFrame previous{};
    (void)poll_keys(previous);

    const auto draw = [&](unsigned heading_offset) {
        const bool leaving = next_page == Page::Leave;
        const unsigned fade = gPaletteFadeInitialGreen;
        auto mod_state = std::tie(gGraphicsGraphicsResolveSpriteModulationColorStateFlag, gPaletteFadeInitialRed,
                                  gPaletteFadeInitialGreen, gPaletteFadeInitialBlue);
        const auto saved_mod = std::apply([](auto... values) { return std::make_tuple(values...); }, mod_state);
        if (!leaving) {
            gGraphicsGraphicsResolveSpriteModulationColorStateFlag = 0x808080;
            gPaletteFadeInitialRed = gPaletteFadeInitialGreen = gPaletteFadeInitialBlue = 0x80;
        }
        if (page == Page::Options) {
            if (leaving || fade != 0)
                render_pause_options(glyphs);
        } else if (menu_mix != 0 && fade != 0) {
            if (page == Page::Confirm) {
                confirmation.draw(glyphs);
            } else {
                const unsigned units = (heading_phase_units + heading_offset) % heading_period;
                const TextWave heading_wave{units * 0x10000u / 213, 2 * pause_item_scale};
                centered_text(glyphs, 160 << 16, 43 << 16, 13, heading_wave, "PAUSE");
                for (int i = 0; i < 4; ++i)
                    text(glyphs, 160, 83 + i * 31, labels[i], i == row);
            }
        }
        mod_state = saved_mod;
    };
    const auto present = [&] {
        const bool leaving = next_page == Page::Leave;
        const unsigned fade = gPaletteFadeInitialGreen;
        const unsigned gameplay_alpha = (fade_ticks - menu_mix) * 256 / fade_ticks;
        unsigned brightness = 128;
        unsigned overlay_alpha = 0;
        unsigned overlay_brightness = 256;
        if (leaving) {
            brightness = fade;
        } else if (gameplay_alpha != 0) {
            overlay_alpha = gameplay_alpha;
            overlay_brightness = 256;
        } else if (fade < 128) {
            overlay_alpha = (128 - fade) * 2;
            overlay_brightness = 128;
        }
        gex_renderer_restore_pause_backdrop(brightness, overlay_alpha, overlay_brightness);
        CEL_DrawCels(1);
        graphics_request_redraw(1);
        graphics_terminate_draw_lists();
    };

    while (!gGameMainLoopState) {
        const int width = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
        gRenderCameraOffsetX = (width - 320) / 2;
        gGraphicsRenderMode = 0;
        gGraphicsViewportWidth = width;
        const auto keys = poll_keys(previous);
        if (gGameMainLoopState)
            break;
        if (next_page == Page::Resume) {
            if (menu_mix == 0)
                break;
            --menu_mix;
        } else if (menu_mix < fade_ticks) {
            ++menu_mix;
        }
        graphics_step_color_transition();
        if (!gObjectPalWaitFadeStateFlag && page != next_page && next_page != Page::Resume) {
            if (next_page == Page::Leave)
                break;
            page = next_page;
            if (page == Page::Options)
                enter_pause_options();
            else
                fade_to(255);
        }
        if (page == Page::Options) {
            if (update_pause_options(keys))
                page = next_page = Page::Root;
        } else if (menu_mix == fade_ticks && page == next_page && !gObjectPalWaitFadeStateFlag) {
            if (page == Page::Confirm) {
                switch (confirmation.update(keys)) {
                case ExitChoice::Cancel:
                    transition_to(Page::Root);
                    break;
                case ExitChoice::Exit:
                    result = row == 2 ? PauseResult::Title : PauseResult::Quit;
                    transition_to(Page::Leave);
                    break;
                case ExitChoice::Pending:
                    break;
                }
            } else if (keys.cancel || (keys.confirm && row == 0)) {
                transition_to(Page::Resume);
            } else if (keys.up || keys.down) {
                row = (row + (keys.up ? 3 : 1)) % 4;
                SND_PlaySoundNoPosition(0x45, 0xff);
            } else if (keys.confirm) {
                SND_PlaySoundNoPosition(0x44, 0xff);
                confirmation = {};
                transition_to(row == 1 ? Page::Options : Page::Confirm);
            }
        }

        if (page != Page::Options && menu_mix != 0 && gPaletteFadeInitialGreen != 0) {
            menu_advance_text_wave_phase(0x10000);
            if (page == Page::Root)
                heading_phase_units = (heading_phase_units + 100) % heading_period;
        }
        draw(0);
        const bool fast = gex_settings_framerate_60() != 0;
        const bool direct = gex_renderer_uses_direct_submission();
        if (fast && direct) {
            // PVR presents are already paced by VBlank; don't race it with a software deadline.
            gTimerCurrentFrameCount = gex_milliseconds();
        } else {
            if (fast && pace_phase == 2 && gTimerCurrentFrameCount)
                ++gTimerCurrentFrameCount; // 33, 33, 34 ms per menu tick.
            UpdateTimer();
        }
        const auto midpoint = static_cast<std::uint32_t>(gTimerCurrentFrameCount) + (pace_phase == 0 ? 16u : 17u);
        pace_phase = fast ? (pace_phase + 1) % 3 : 0;
        update_music_fade(0);
        present();

        if (!fast)
            continue;
        if (!direct) {
            const auto time_until_midpoint = [midpoint] {
                return static_cast<std::int32_t>(midpoint - gex_milliseconds());
            };
            if (time_until_midpoint() <= -8)
                continue;
            {
                gex::PerfWaitScope wait_scope;
                while (time_until_midpoint() > 0)
                    gex_sleep(0);
            }
        }
        // Redraw at half a tick without consuming input or stepping the transition.
        const auto selection_phase = gMenuMainTextWavePhase;
        menu_advance_text_wave_phase(0x8000);
        draw(50);
        update_music_fade(1);
        present();
        gMenuMainTextWavePhase = selection_phase;
    }
    active = false;
    gex_renderer_release_pause_backdrop();
    state = saved;
    if (result == PauseResult::Resume)
        fade_state = saved_fade;
    if (result != PauseResult::Resume || gGameMainLoopState)
        MUS_Stop();
    gex_music_set_pause_fade(256, 0);
    gMusicPlaybackPaused = 0;
    gInputCharacterCode = 0;
    return result;
}
// --- pause_capture_backdrop ---
extern "C" short gMenuPauseControlKeys[];
extern "C" void pause_capture_backdrop(void) {
    // Direct renderers replay their saved draws for a frozen frame.
    if (gex_renderer_uses_direct_submission())
        return;
    const int width = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
    auto *sourceRow = gFramebufferPtr;
    auto *backdropRow = gFramebufferPtr + 240 * 1024;
    for (int row = 0xf0; row; --row) {
        std::memcpy(backdropRow, sourceRow, static_cast<size_t>(width) * sizeof(*sourceRow));
        sourceRow += 1024;
        backdropRow += 1024;
    }
    // Dim each RGB channel independently so shifting cannot bleed across channel boundaries.
    auto *pixels = gFramebufferPtr + 240 * 1024;
    for (int dimRow = 0xf0; dimRow; --dimRow) {
        for (int column = 0; column < width; ++column)
            pixels[column] = (pixels[column] & 0x7bde) >> 1;
        pixels += 1024;
    }
    // Keep the dimmed image visible through the pause overlay's color-keyed pixels.
    short key = gMenuPauseControlKeys[0];
    short *palette = gMenuPauseControlKeys;
    const int overlayX = (width - 0x8a) / 2;
    auto *overlay = reinterpret_cast<short *>(gFramebufferPtr + 346 * 1024 + overlayX);
    for (int overlayRow = 0x1b; overlayRow; --overlayRow) {
        for (int overlayColumn = 0; overlayColumn < 0x8a; ++overlayColumn) {
            short value = *palette++;
            if (key != value)
                overlay[overlayColumn] = value;
        }
        overlay += 1024;
    }
}

// --- pause_effect_seed_motion_at_screen_edge ---
extern "C" {

void pause_effect_seed_motion_at_screen_edge(void) {
    unsigned int randomValue;
    int randomCoordinate;

    randomValue = UTL_ReallyRandom32();
    switch (randomValue & 3) {
    case 0:
        gGamePauseEffectX = 0;
        randomCoordinate = UTL_ReallyRandom(0xf0);
        gGamePauseEffectY = randomCoordinate << 16;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate + 0x10) * 0x10000;
        break;
    case 1:
        gGamePauseEffectX = 0x13f0000;
        randomCoordinate = UTL_ReallyRandom(0xf0);
        gGamePauseEffectY = randomCoordinate << 16;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate + 0x90) * 0x10000;
        break;
    case 2:
        randomCoordinate = UTL_ReallyRandom(0x140);
        gGamePauseEffectX = randomCoordinate << 16;
        gGamePauseEffectY = 0;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate - 0x30) * 0x10000;
        break;
    case 3:
        randomCoordinate = UTL_ReallyRandom(0x140);
        gGamePauseEffectX = randomCoordinate << 16;
        gGamePauseEffectY = 0xef0000;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate + 0x50) * 0x10000;
        break;
    }

    gGamePauseEffectSpawnTimer = 0;
    gGamePauseEffectAngle &= 0xff0000;
}

void GEX_AfterTarget(void) {}
}
