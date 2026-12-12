#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/save.h"
#include "gex/game/title_entry.h"
#include "gex/game/gob.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/game/pause_menu.h"

#include "gex/engine/audio_api.h"
#include "gex/engine/globals.h"
#include "menu_text.h"

namespace {
enum class TitleExitStage { Inactive, Opening, Confirming, Cancelling, Quitting, Returning };
TitleExitStage title_exit_stage = TitleExitStage::Inactive;
gex::menu::ExitConfirmation title_exit_confirmation;

bool title_exit_visible() {
    return title_exit_stage == TitleExitStage::Confirming || title_exit_stage == TitleExitStage::Cancelling ||
           title_exit_stage == TitleExitStage::Quitting;
}
} // namespace

extern "C" {
void GFX_Fade(int duration, int redMin, int redMax, int greenMin, int greenMax, int blueMin, int blueMax);
void pal_wait_for_fade(void);
}

// --- main_menu_button_do_it ---
extern "C" {
extern "C" void MainMenuButtonDoIt() {}
}

// --- main_menu_button_draw ---

extern "C" {

extern const char *const gMenuMainLevelLabels[2];

void menu_advance_text_wave_phase(int scale);
void MainMenuButtonDraw(GXObject *gob) {
    int frame;
    int wave;
    gob->gob_flags2 |= 0x1000000;
    if (OBI_CheckRemoveObject(gob))
        return;
    if ((gob->gob_work7 & 1) || title_exit_visible())
        return;
    if ((gob->gob_work7 & 0x40000000) && (gLevelEntryMetadataTable[gCurrentLevelId].info & 0x200))
        return;
    if ((gob->gob_work7 & 0x80000000) && !(gLevelEntryMetadataTable[gCurrentLevelId].info & 0x200))
        return;
    frame = gob->gob_currentFrameIndex;
    wave = -1;
    if (!frame)
        wave = gMenuMainTextWavePhase;
    int drawX = gob->gob_xpos;
    const int activeLevelIndex =
        (gLevelLoadedLevelIndex >= 0 && gLevelLoadedLevelIndex < 1000) ? gLevelLoadedLevelIndex : gCurrentLevelIndex;
    if (activeLevelIndex == 68 && gGraphicsFramebufferWidth > 320 && gGraphicsRenderMode == 0 &&
        gGraphicsViewportWidth >= gGraphicsFramebufferWidth && gob->gob_work5 != 4) {
        const char *label = nullptr;
        int charAdv = 0xb0000;
        switch (gob->gob_work5) {
        case 1:
            label = gMenuMainLevelLabels[gob->gob_work6];
            break;
        case 2:
            label = kTitleScreenEntries[gob->gob_work6].name;
            break;
        case 6:
            label = gob->work_ptr_slot<char>(1);
            charAdv = 0x100000;
            break;
        default:
            label = gob->work_ptr_slot<char>(1);
            break;
        }
        if (label) {
            const unsigned int scale10 = (static_cast<unsigned int>(gob->gob_work7) >> 8) & 0xffu;
            if (scale10 != 0 && scale10 != 10)
                charAdv = (static_cast<int>(scale10) * charAdv) / 10;
            int widthFixed = 0;
            for (const char *p = label; *p; ++p)
                widthFixed += (*p == ' ') ? ((charAdv >> 1) + 0x20000) : (charAdv + 0x20000);
            const int leftPx = (gob->gob_xpos - gLevelM1PlayLevelStateFlag) >> 16;
            const int centerPx = leftPx + (widthFixed >> 17);
            const int extraWidth = gGraphicsFramebufferWidth - 320;
            const int spreadPx = ((centerPx - 160) * extraWidth) / 320;
            drawX += spreadPx << 16;
        }
    }
    switch (gob->gob_work5) {
    case 1:
        PrintWithFont(drawX, gob->gob_ypos, 0x5b, gob->gob_work0, 0x7b, wave,
                      const_cast<char *>(gMenuMainLevelLabels[gob->gob_work6]), 0);
        break;
    case 2:
        PrintWithFont(drawX, gob->gob_ypos, 0x5b, gob->gob_work0, 0x7b, wave,
                      const_cast<char *>(kTitleScreenEntries[gob->gob_work6].name), 0);
        break;
    default:
        PrintWithFont(drawX, gob->gob_ypos, 0x5b, gob->gob_work0, 0x7b, wave, gob->work_ptr_slot<char>(1), 0);
        break;
    case 4:
        gob->gob_currentFrameIndex = 0;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        break;
    case 6:
        PrintWithFont(drawX, gob->gob_ypos, 0x5a, gob->gob_work0, 0x7b, wave, gob->work_ptr_slot<char>(1), 0);
        break;
    }
    gob->gob_currentFrameIndex = frame;
    if (!frame) {
        int scale = 0x10000;
        switch (gob->gob_work7 & 0xc) {
        case 0:
            scale = 0x10000;
            break;
        case 4:
            scale = 0x8000;
            break;
        case 8:
            scale = 0x5555;
            break;
        }
        menu_advance_text_wave_phase(scale);
    }
}
}

// --- main_menu_button_init ---
extern "C" {

extern void menu_link_button_animation_entry(GXObject *);
void MainMenuButtonInit(GXObject *gob) {
    gLevelTransitionRequested = 1;
    gLevelMainStateFlag = 0;
    switch (gob->gob_work5) {
    case 1:
        if (gob->gob_work0 == 2) {
            if (gMenuMainStateFlag)
                gob->gob_work6 = 1;
            else
                gob->gob_work6 = 0;
        } else if (gob->gob_work0 == 4) {
            if (gLevelLoadedObjectListEnd)
                gob->gob_work6 = 1;
            else
                gob->gob_work6 = 0;
        } else if (gob->gob_work0 == 6) {
            if (gLevelObjectListEnd)
                gob->gob_work6 = 1;
            else
                gob->gob_work6 = 0;
        } else
            gob->gob_work6 = 1;
        break;
    case 2:
        gob->gob_work6 = 0;
        break;
    default:
        gob->gob_work6 = 0;
    }
    if (gCurrentLevelIndex == 0x41 && (gob->gob_work0 == 2 || gob->gob_work0 == 1))
        gob->gob_currentFrameIndex = 0;
    else
        gob->gob_currentFrameIndex = -1;
    if (gob->gob_work5 == 3)
        menu_link_button_animation_entry(gob);
}
}

// --- main_menu_controller_do_it ---
extern "C" {
extern "C" void MainMenuControllerDoIt() {}
}

// --- main_menu_controller_draw ---
extern "C" {

extern int gLevelMenuAnimationFrames[];
extern int gObjectPalWaitFadeStateFlag;

static int gMainMenuOptionsFadePending = 0;

void menu_advance_random_generators(void);
void menu_draw_vertical_decoration(GXObject *gob);
void menu_draw_sliding_decoration(GXObject *gob);
int menu_update_item_and_query_links(int item, unsigned int direction);
int GX_Resolve(void);
void PasswordEnterLevel(void);
void music_stop_unless_level_reuses_track(int flag);
void input_restore_saved_bindings(void);
void PostMessageCloseWindow(void);
GXObject *GOB_FindWithWork0(int type, int work);
void gex_options_menu_enter(void);
void OptionsMenuDraw(GXObject *gob);
void PasswordMenuDraw(GXObject *gob);
void PasswordKeyHintsDraw(GXObject *gob);

static bool draw_title_exit_confirmation() {
    if (!gObjectPalWaitFadeStateFlag) {
        switch (title_exit_stage) {
        case TitleExitStage::Opening:
            title_exit_stage = TitleExitStage::Confirming;
            GFX_Fade(8, 0, 255, 0, 255, 0, 255);
            break;
        case TitleExitStage::Cancelling:
            title_exit_stage = TitleExitStage::Returning;
            GFX_Fade(8, 0, 255, 0, 255, 0, 255);
            break;
        case TitleExitStage::Quitting:
            title_exit_stage = TitleExitStage::Inactive;
            PostMessageCloseWindow();
            return true;
        default:
            break;
        }
    }
    if (!title_exit_visible())
        return false;

    const auto keys = gex::menu::read_menu_keys();
    if (title_exit_stage == TitleExitStage::Confirming && !gObjectPalWaitFadeStateFlag) {
        const auto choice = title_exit_confirmation.update(keys);
        if (choice != gex::menu::ExitChoice::Pending) {
            title_exit_stage =
                choice == gex::menu::ExitChoice::Exit ? TitleExitStage::Quitting : TitleExitStage::Cancelling;
            GFX_Fade(8, 0, 0, 0, 0, 0, 0);
        }
    }
    menu_advance_text_wave_phase(0x10000);
    title_exit_confirmation.draw(GOB_FindWithWork0(0x7b, 1), "Confirm exit");
    return true;
}

void MainMenuControllerDraw(GXObject *gob) {
    int menuInputDirection;
    GXObject *button;

    if (gLevelMapPasswordRestoreMode)
        return;
    if (!gob->gob_work6)
        title_exit_stage = TitleExitStage::Inactive;
    menu_advance_random_generators();
    if (draw_title_exit_confirmation())
        return;
    switch (gob->gob_state) {
    case 0:
        if (gob->gob_work7 + 15 <= gGameFrameCounter) {
            gob->gob_work1 = 0x12c0000;
            gob->gob_work2 = 0xf00000;
            gob->gob_work4 = 0xfe0000;
            gob->gob_yVel = 0xc90000;
            gob->gob_yAccl = 0;
            gob->gob_xVel = 0x10000;
            gob->gob_state++;
        }
        break;
    case 1:
        menu_draw_vertical_decoration(gob);
        if (gob->gob_work7 + 0x2d <= gGameFrameCounter)
            gob->gob_state++;
        break;
    case 2:
        menu_draw_vertical_decoration(gob);
        menu_draw_sliding_decoration(gob);
        break;
    }
    if (title_exit_stage != TitleExitStage::Inactive) {
        if (title_exit_stage == TitleExitStage::Returning && !gObjectPalWaitFadeStateFlag)
            title_exit_stage = TitleExitStage::Inactive;
        gInputCharacterCode = 0;
        return;
    }
    if (gMainMenuOptionsFadePending) {
        gInputCharacterCode = 0;
        if (!gObjectPalWaitFadeStateFlag) {
            gMainMenuOptionsFadePending = 0;
            gex_save_set_active_slot(-1);
            gex_options_menu_enter();
            button = GOB_FindWithWork0(0x7b, 1);
            if (button)
                button->gob_work7 |= 1;
            button = GOB_FindWithWork0(0x7b, 2);
            if (button)
                button->gob_work7 |= 1;
            button = GOB_FindWithWork0(0x7b, 3);
            if (button)
                button->set_draw_fn(OptionsMenuDraw);
            button = GOB_FindWithWork0(0x7b, 4);
            if (button)
                button->gob_work7 |= 1;
            gLevelMapPasswordCursorIndex = 0;
            gLevelMapPasswordExpiryFrame = gGameFrameCounter + 2;
            gLevelMapPasswordRestoreMode = 1;
            gLevelMapPasswordEntryMode = 0;
            gInputMovementFrozen = 0;
        }
        return;
    }
    if (gLevelSelectReturnRequested && reinterpret_cast<unsigned char *>(&gInputControllers)[0x16])
        gGameLevelFlowState = 0;
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x11])
        menuInputDirection = 0x10;
    else
        menuInputDirection = reinterpret_cast<unsigned char *>(&gInputControllers)[0x12] ? 0x20 : 0;
    if (gob->gob_work6 && menuInputDirection) {
        gob->gob_work6 = menu_update_item_and_query_links(gob->gob_work6, menuInputDirection | 4);
        menu_update_item_and_query_links(gob->gob_work6, 0xa);
        SND_PlaySoundNoPosition(0x45, 0xff);
    }
    switch (gCurrentCheatCode) {
    case 9:
        gLevelRemoteCollectionFlags[0x1c] |= 2;
        gLevelRemoteCollectionFlags[0x1d] |= 2;
        gLevelRemoteCollectionFlags[0x1e] |= 2;
        gLevelRemoteCollectionFlags[0x1f] |= 2;
        gLevelRemoteCollectionFlags[0x3e] |= 2;
        gLevelRemoteCollectionFlags[0x88] |= 2;
        gLevelRemoteCollectionFlags[0x89] |= 2;
        gLevelRemoteCollectionFlags[0x8a] |= 2;
        gCurrentCheatCode = 0xb;
        gGameLevelFlowState = 4;
        gTitleScreenCheatProcessed = 1;
        break;
    case 10:
        gCurrentCheatCode = 0xb;
        gCurrentLevelIndex = 0;
        gGameLevelFlowState = 3;
        gLevelSelectReturnRequested = 1;
        gLevelSelectScreenIndex = 1;
        gTitleScreenCheatProcessed = 1;
        break;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] || gInputCharacterCode == 0xd) {
        switch (gob->gob_work6) {
        case 1: {
            SND_PlaySoundNoPosition(0x44, 0xff);
            GFX_Fade(10, 0, 0, 0, 0, 0, 0);
            pal_wait_for_fade();
            auto *font = GOB_FindWithWork0(0x7b, 1);
            if (!font) {
                GFX_Fade(8, 0, 255, 0, 255, 0, 255);
                return;
            }
            gex::menu::cache_pause_font(*font);
            const int chosenSlot = gex_save_menu_run(font);
            if (chosenSlot == GEX_SAVE_MENU_CANCEL) {
                GFX_Fade(8, 0, 255, 0, 255, 0, 255);
                return;
            }
            if (chosenSlot != GEX_SAVE_MENU_PASSWORD)
                gPasswordEnter[0] = 0;
            PasswordEnterLevel();
            if (chosenSlot == GEX_SAVE_MENU_PASSWORD)
                gex_save_set_active_slot(-1);
            else
                gex_save_load_slot(chosenSlot);
            gAudioSoundEffectsPlaybackEnabled = gMenuMainStateFlag;
            gAudioVoiceEffectsPlaybackEnabled = gLevelObjectListEnd;
            music_stop_unless_level_reuses_track(1);
            gLevelTransitionRequested = 1;
            gAudioMusicPlaybackEnabled = gLevelLoadedObjectListEnd;
            input_restore_saved_bindings();
            return;
        }
        case 2:
            SND_PlaySoundNoPosition(0x44, 0xff);
            title_exit_confirmation = {};
            title_exit_stage = TitleExitStage::Opening;
            GFX_Fade(8, 0, 0, 0, 0, 0, 0);
            gInputCharacterCode = 0;
            return;
        case 3:
            SND_PlaySoundNoPosition(0x44, 0xff);
            GFX_Fade(8, 0, 0, 0, 0, 0, 0);
            gMainMenuOptionsFadePending = 1;
            gInputCharacterCode = 0;
            return;
        }
        return;
    }
    if (*(int *)(reinterpret_cast<unsigned char *>(&gInputControllers) + 0x20)) {
        gLevelMapSelectionInitialized = 0;
        return;
    }
    if (++gLevelMapSelectionInitialized > 0x384) {
        if (++gLevelStreamingRetryCount >= 3)
            gLevelStreamingRetryCount = 0;
        gInputActionButtonBindings[5] = 6;
        gInputActionButtonBindings[6] = 5;
        gCurrentLevelIndex = *(gLevelMenuAnimationFrames + gLevelStreamingRetryCount);
        gDemoQueued = 1;
        gLevelTransitionRequested = 1;
        while (!GX_Resolve())
            ;
        gAudioSoundEffectsPlaybackEnabled = gMenuMainStateFlag;
        gAudioVoiceEffectsPlaybackEnabled = gLevelObjectListEnd;
        if (!gLevelLoadedObjectListEnd)
            MUS_Stop();
        gAudioMusicPlaybackEnabled = gLevelLoadedObjectListEnd;
    }
}
}
