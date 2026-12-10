#include "gex/game/save.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/object_storage.h"
#include "gex/game/password.h"
#include "menu_text.h"

#include <cstdio>
#include <cstring>

extern "C" {
extern volatile int gGameMainLoopState;
extern const char kPasswordCharacterSet[16];

void television_static_overlay_draw(GXObject *);
void graphics_step_color_transition();
void graphics_request_redraw(int);
int CEL_PresentInterpolatedHalfStep();
void CEL_DrawCels(int);
int UpdateTimer();
void input_pump_while_game_frozen();
void GXINP_ReadPads();
void GFX_Fade(int, int, int, int, int, int, int);
void pal_wait_for_fade();
void GFX_DrawRectHelper(int, int, int, int, unsigned, unsigned);
void menu_advance_text_wave_phase(int);
}

namespace {

enum class Action { Play, Copy, Erase, EnterPassword, ExportPassword, Back };
enum class Page { Slots, Actions, Copy, Erase, EnterPassword, ExportPassword };

constexpr const char *labels[]{"Play", "Copy", "Erase", "Enter password", "Export password", "Back"};
constexpr int scale = 6;
constexpr unsigned border = 0x1de8;
constexpr unsigned highlight = 0x3fe0;
constexpr unsigned fill = 0x0845;
constexpr int stay = -3;

struct Menu {
    Page page{Page::Slots};
    int slot;
    int target{};
    Action action{Action::Play};
    int letter{};
    char password[gex::password_length + 1]{};
    char notice[64]{};
    int notice_frames{};
};

struct Input {
    int character;
    bool up, down, left, right, confirm, cancel;
};

Input input() {
    const auto *pad = reinterpret_cast<const unsigned char *>(&gInputControllers);
    const int ch = gInputCharacterCode;
    gInputCharacterCode = 0;
#if defined(__DREAMCAST__) || defined(__ANDROID__)
    const bool back = pad[0x13] != 0;
#else
    const bool back = pad[0x15] != 0;
#endif
    return {ch,
            pad[0x11] || ch == 0x26,
            pad[0x12] || ch == 0x28,
            pad[0x0f] || ch == 0x25,
            pad[0x10] || ch == 0x27,
            pad[0x14] || ch == '\r' || ch == ' ',
            back || ch == 0x1b};
}

void rect(int x, int y, int w, int h, unsigned color) {
    GFX_DrawRectHelper(x * 65536, y * 65536, w * 65536, h * 65536, color, 0);
}

void box(int x, int y, int w, int h, unsigned color) {
    constexpr std::uint8_t slot_opacity = 77;
    gex::draw_alpha_rect((x + 2) * 65536, (y + 2) * 65536, (w - 4) * 65536, (h - 4) * 65536, fill, slot_opacity);
    rect(x, y, w, 2, color);
    rect(x, y + h - 2, w, 2, color);
    rect(x, y + 2, 2, h - 4, color);
    rect(x + w - 2, y + 2, 2, h - 4, color);
}

void text(GXObject *font, int center, int y, const char *label, bool selected = false, int size = scale) {
    gex::menu::centered_text(font, center << 16, y << 16, size, selected, label);
}

void render_title_static() {
    for (const auto &list : gLevelObjectLists) {
        for (auto *object = static_cast<GXObject *>(list.head); object && object->next(); object = object->next()) {
            if (!(object->gob_flags & 0x100000) && object->draw_fn() == television_static_overlay_draw)
                television_static_overlay_draw(object);
        }
    }
}

void render(GXObject *font, const Menu &menu, const GexSaveSlotSummary *slots) {
    const bool copying = menu.page == Page::Copy;
    for (int i = 0; i < GEX_SAVE_SLOT_COUNT; ++i) {
        const int x = 12 + i * 100;
        const bool focused = copying ? i == menu.target : i == menu.slot && menu.page == Page::Slots;
        box(x, 24, 96, 80, focused ? highlight : i == menu.slot ? 0x2ef3 : border);
        char label[24];
        std::snprintf(label, sizeof(label), "Slot %d", i + 1);
        text(font, x + 48, 52, label, focused, 7);
        if (slots[i].occupied) {
            std::snprintf(label, sizeof(label), "Levels: %d", slots[i].levels_cleared);
            text(font, x + 48, 82, label, false, 5);
        } else {
            text(font, x + 48, 82, "EMPTY");
        }
    }

    if (menu.page == Page::EnterPassword || menu.page == Page::ExportPassword) {
        const bool entering = menu.page == Page::EnterPassword;
        text(font, 160, 132, labels[static_cast<int>(entering ? Action::EnterPassword : Action::ExportPassword)]);
        for (int i = 0; i < gex::password_length; ++i) {
            const int x = 76 + i * 24;
            const bool selected = entering && menu.letter == i;
            const char letter[]{menu.password[i], '\0'};
            text(font, x, 174, letter, selected, 9);
            if (selected)
                rect(x - 7, 182, 14, 2, highlight);
        }
        if (!entering)
            text(font, 160, 207, "Back", true);
    } else if (menu.page == Page::Copy || menu.page == Page::Erase) {
        char prompt[48];
        if (copying)
            std::snprintf(prompt, sizeof(prompt), "COPY DECK %d TO DECK %d?", menu.slot + 1, menu.target + 1);
        else
            std::snprintf(prompt, sizeof(prompt), "ERASE DECK %d?", menu.slot + 1);
        text(font, 160, 154, prompt);
    } else {
        for (int i = 0; i < 6; ++i) {
            const int x = i < 3 ? 63 : 209;
            const int y = 131 + (i % 3) * 25;
            text(font, x, y, labels[i], menu.page == Page::Actions && static_cast<int>(menu.action) == i);
        }
    }
    if (menu.notice_frames)
        text(font, 160, 208, menu.notice, false, 5);
    else if (!gex_platform_save_available() && (menu.page == Page::Slots || menu.page == Page::Actions))
        text(font, 160, 208, "NO VMU DETECTED - SAVES DISABLED", false, 4);
}

void select_sound() {
    SND_PlaySoundNoPosition(0x45, 0xff);
}

void notice(Menu &menu, const char *message, int a = 0, int b = 0) {
    std::snprintf(menu.notice, sizeof(menu.notice), message, a, b);
    menu.notice_frames = 90;
}

int update(Menu &menu, const Input &keys, const GexSaveSlotSummary *slots) {
    // A letter can also be bound to a gameplay action (for example X to Jump).
    if (menu.page == Page::EnterPassword &&
        ((keys.character >= 'a' && keys.character <= 'z') || (keys.character >= 'A' && keys.character <= 'Z'))) {
        menu.notice_frames = 0;
        menu.password[menu.letter] = static_cast<char>(keys.character & ~0x20);
        if (menu.letter < gex::password_length - 1)
            ++menu.letter;
        select_sound();
        return stay;
    }
    if (keys.cancel) {
        select_sound();
        if (menu.page == Page::Slots)
            return GEX_SAVE_MENU_CANCEL;
        menu.page = menu.page == Page::Actions ? Page::Slots : Page::Actions;
        menu.notice_frames = 0;
        return stay;
    }
    if (menu.page == Page::EnterPassword) {
        if (keys.confirm) {
            if (PasswordIsValid(menu.password)) {
                std::memcpy(gPasswordEnter, menu.password, sizeof(menu.password));
                return GEX_SAVE_MENU_PASSWORD;
            }
            std::snprintf(menu.notice, sizeof(menu.notice), "%s", STRING_WRONG);
            menu.notice_frames = 90;
            SND_PlaySoundNoPosition(0x76, 0xff);
        } else if (keys.left || keys.right || keys.character == '\b') {
            menu.letter = (menu.letter + (keys.right ? 1 : gex::password_length - 1)) % gex::password_length;
            select_sound();
        } else if (keys.up || keys.down) {
            menu.notice_frames = 0;
            const auto *found =
                static_cast<const char *>(std::memchr(kPasswordCharacterSet, menu.password[menu.letter], 16));
            const int index = found ? static_cast<int>(found - kPasswordCharacterSet) : 0;
            menu.password[menu.letter] = kPasswordCharacterSet[(index + (keys.up ? 1 : 15)) % 16];
            select_sound();
        }
        return stay;
    }
    if (menu.page == Page::Slots) {
        if (keys.left || keys.right) {
            menu.slot = (menu.slot + (keys.right ? 1 : GEX_SAVE_SLOT_COUNT - 1)) % GEX_SAVE_SLOT_COUNT;
            select_sound();
        } else if (keys.down || keys.confirm) {
            menu.page = Page::Actions;
            menu.action = Action::Play;
            select_sound();
        }
    } else if (menu.page == Page::Actions) {
        const int action = static_cast<int>(menu.action);
        if (keys.left || keys.right) {
            menu.action = static_cast<Action>((action + 3) % 6);
            select_sound();
        } else if (keys.up || keys.down) {
            const int row = action % 3;
            if (keys.up && row == 0)
                menu.page = Page::Slots;
            else
                menu.action = static_cast<Action>(action - row + (row + (keys.up ? 2 : 1)) % 3);
            select_sound();
        } else if (keys.confirm) {
            menu.notice_frames = 0;
            SND_PlaySoundNoPosition(0x44, 0xff);
            if (menu.action == Action::Play)
                return menu.slot;
            if (menu.action == Action::Back)
                return GEX_SAVE_MENU_CANCEL;
            if (menu.action == Action::EnterPassword) {
                std::memset(menu.password, kPasswordCharacterSet[0], gex::password_length);
                menu.letter = 0;
                menu.page = Page::EnterPassword;
            } else if (!slots[menu.slot].occupied) {
                notice(menu, "DECK %d IS EMPTY", menu.slot + 1);
            } else if (menu.action == Action::Copy) {
                menu.target = (menu.slot + 1) % GEX_SAVE_SLOT_COUNT;
                menu.page = Page::Copy;
            } else if (menu.action == Action::Erase) {
                menu.page = Page::Erase;
            } else if (gex_save_export_password(menu.slot, menu.password)) {
                menu.page = Page::ExportPassword;
            }
        }
    } else if (menu.page == Page::Copy && (keys.left || keys.right || keys.up || keys.down)) {
        do {
            menu.target = (menu.target + (keys.left || keys.up ? GEX_SAVE_SLOT_COUNT - 1 : 1)) % GEX_SAVE_SLOT_COUNT;
        } while (menu.target == menu.slot);
        select_sound();
    } else if (keys.confirm) {
        SND_PlaySoundNoPosition(0x44, 0xff);
        if (menu.page == Page::Copy) {
            if (gex_save_copy_slot(menu.slot, menu.target))
                notice(menu, "COPIED DECK %d TO DECK %d", menu.slot + 1, menu.target + 1);
            else
                notice(menu, "COPY FAILED");
        } else if (menu.page == Page::Erase) {
            if (gex_save_erase_slot(menu.slot))
                notice(menu, "DECK %d ERASED", menu.slot + 1);
            else
                notice(menu, "ERASE FAILED");
        }
        menu.page = Page::Actions;
    }
    return stay;
}

} // namespace

int gex_save_menu_run(GXObject *font) {
    gex_save_init();
    gex_save_reload();
    Menu menu{Page::Slots, gex_save_get_last_slot()};
    CEL_DrawCels(0);
    gInputCharacterCode = 0;
    GFX_Fade(8, 0, 255, 0, 255, 0, 255);

    for (unsigned frame = 0; gGameMainLoopState != 2; ++frame) {
        GexSaveSlotSummary slots[GEX_SAVE_SLOT_COUNT]{};
        for (int i = 0; i < GEX_SAVE_SLOT_COUNT; ++i)
            gex_save_get_slot_summary(i, &slots[i]);

        render_title_static();
        menu_advance_text_wave_phase(0x10000);
        render(font, menu, slots);
        graphics_step_color_transition();
        CEL_PresentInterpolatedHalfStep();
        const int running = UpdateTimer() | gGraphicsRedrawRequested;
        CEL_DrawCels(running);
        graphics_request_redraw(running);

        if (menu.notice_frames)
            --menu.notice_frames;
        input_pump_while_game_frozen();
        GXINP_ReadPads();
        const auto keys = input();
        if (frame == 0 || gGameMainLoopState == 2)
            continue;
        const int result = update(menu, keys, slots);
        if (result != stay) {
            GFX_Fade(10, 0, 0, 0, 0, 0, 0);
            pal_wait_for_fade();
            CEL_DrawCels(0);
            return result;
        }
    }
    CEL_DrawCels(0);
    return GEX_SAVE_MENU_CANCEL;
}
