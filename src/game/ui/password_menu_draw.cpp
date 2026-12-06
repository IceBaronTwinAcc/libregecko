#include "gex/engine/audio_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
extern "C" {

void MainMenuButtonDraw(GXObject *);
GXObject *GOB_FindWithWork0(int, int);
int PasswordIsValid(unsigned char *);
void PasswordEnterLevel(void);
void music_stop_unless_level_reuses_track(int);
void input_restore_saved_bindings(void);
void PasswordMenuDraw(GXObject *gob) {
    char *oldText = gob->work_ptr_slot<char>(1);
    int oldX = gob->gob_xpos, oldY = gob->gob_ypos, oldFrame = gob->gob_currentFrameIndex;
    GXObject *button;
    int i;
    char str[2];
    gob->gob_currentFrameIndex = -1;
    if (gGameFrameCounter > gLevelMapPasswordExpiryFrame) {
        gLevelMapPasswordEntryMode = 0;
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] || gInputCharacterCode == 0xd) {
            if (PasswordIsValid(reinterpret_cast<unsigned char *>(gPasswordEnter))) {
                PasswordEnterLevel();
                gAudioSoundEffectsPlaybackEnabled = gMenuMainStateFlag;
                gAudioVoiceEffectsPlaybackEnabled = gLevelObjectListEnd;
                music_stop_unless_level_reuses_track(1);
                gLevelTransitionRequested = 1;
                gAudioMusicPlaybackEnabled = gLevelLoadedObjectListEnd;
                input_restore_saved_bindings();
                gInputMovementFrozen = 0;
            } else {
                SND_PlaySoundNoPosition(0x76, 0xff);
                gLevelMapPasswordEntryMode = 1;
                gLevelMapPasswordExpiryFrame = gGameFrameCounter + 0x1e;
            }
#ifdef __DREAMCAST__
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] || gInputCharacterCode == 0x1b) {
#else
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] || gInputCharacterCode == 0x1b) {
#endif
            gob->gob_xpos = 0x280000;
            gob->gob_ypos = 0x500000;
            gob->set_work_ptr_slot(1, gPasswordEnter);
            gob->gob_currentFrameIndex = 0;
            MainMenuButtonDraw(gob);
            gob->set_draw_fn(MainMenuButtonDraw);
            gLevelMapPasswordRestoreMode = 0;
            button = GOB_FindWithWork0(0x7b, 1);
            button->gob_work7 &= ~1;
            button = GOB_FindWithWork0(0x7b, 2);
            button->gob_work7 &= ~1;
            button = GOB_FindWithWork0(0x7b, 4);
            button->gob_work7 |= 1;
            button->set_draw_fn(MainMenuButtonDraw);
            SND_PlaySoundNoPosition(0x44, 0xff);
            gInputMovementFrozen = 0;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x11] || gInputCharacterCode == 0x26) {
            if (++gPasswordEnter[gLevelMapPasswordCursorIndex] > 'Z')
                gPasswordEnter[gLevelMapPasswordCursorIndex] = 'A';
            SND_PlaySoundNoPosition(0x45, 0xff);
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x12] || gInputCharacterCode == 0x28) {
            if (--gPasswordEnter[gLevelMapPasswordCursorIndex] < 'A')
                gPasswordEnter[gLevelMapPasswordCursorIndex] = 'Z';
            SND_PlaySoundNoPosition(0x45, 0xff);
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x0f] || gInputCharacterCode == 0x25 ||
                   gInputCharacterCode == 8) {
            if (gLevelMapPasswordCursorIndex) {
                gLevelMapPasswordCursorIndex--;
                SND_PlaySoundNoPosition(0x45, 0xff);
            }
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x10] || gInputCharacterCode == 0x27) {
            if (gLevelMapPasswordCursorIndex < 7) {
                gLevelMapPasswordCursorIndex++;
                SND_PlaySoundNoPosition(0x45, 0xff);
            }
        } else if ((gInputCharacterCode >= 'a' && gInputCharacterCode <= 'z') ||
                   (gInputCharacterCode >= 'A' && gInputCharacterCode <= 'Z')) {
            if (gInputCharacterCode > 'Z')
                gInputCharacterCode -= 0x20;
            if (gLevelMapPasswordCursorIndex != 7 ||
                gPasswordEnter[gLevelMapPasswordCursorIndex] != gInputCharacterCode)
                SND_PlaySoundNoPosition(0x45, 0xff);
            gPasswordEnter[gLevelMapPasswordCursorIndex] = gInputCharacterCode;
            if (gLevelMapPasswordCursorIndex < 7)
                gLevelMapPasswordCursorIndex++;
        }
    }
    if (gLevelMapPasswordEntryMode) {
        gob->set_work_ptr_slot(1, STRING_WRONG);
        gob->gob_xpos = 0x280000;
        gob->gob_ypos = 0x500000;
        gob->gob_currentFrameIndex = 0;
        MainMenuButtonDraw(gob);
    } else {
        gob->set_work_ptr_slot(1, str);
        str[1] = 0;
        gob->gob_xpos = 0x280000;
        gob->gob_ypos = 0x500000;
        for (i = 0; i < 8; i++) {
            gob->gob_currentFrameIndex = gLevelMapPasswordCursorIndex == i ? 0 : -1;
            str[0] = gPasswordEnter[i];
            MainMenuButtonDraw(gob);
            gob->gob_xpos += 0x120000;
        }
    }
    gob->set_work_ptr_slot(1, oldText);
    gob->gob_xpos = oldX;
    gob->gob_ypos = oldY;
    gob->gob_currentFrameIndex = oldFrame;
}
}
