#include "gex/game/globals.h"
#include "gex/game/level_entry.h"
#include "gex/game/voice_animation.h"
#include "gex/game/title_entry.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/game/object_storage.h"

#include "gex/engine/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/engine/script_api.h"
#include "gex/game/ui_api.h"

// --- main_menu_controller_section ---

extern "C" {
extern int gLevelMusicState;
extern int gMusicEnabled;

int music_readiness_stub(void);
int MUS_QueuePlay(int music);
void MUS_PlayMusic(void);
void menu_apply_button_remap(void);
void music_stop_unless_level_reuses_track(int flag);
void menu_select_item_and_reset_text_wave(GXObject *gob, int item);
void GOB_UpdateWorkState(GXObject *gob);
GXObject *GOB_FindWithWork0(int type, int work);
void menu_assign_button_name(int item, int *key);
}
extern "C" {
void main_menu_object_controller_do_it(GXObject *gob) {
    GXObject *button;
    int delta;
    int old;
    int music;
    int *key;

    if (gLevelMusicState && music_readiness_stub()) {
        MUS_QueuePlay(gLevelMusicState);
        gLevelMusicState = 0;
        MUS_PlayMusic();
        gMusicEnabled = 1;
    }
    if (!gob->gob_work2 || !gob->gob_work3) {
        menu_select_item_and_reset_text_wave(gob, gob->gob_work4);
        return;
    }
    if (gob->gob_work4 == 0x15 && reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
        menu_apply_button_remap();
        gGameLevelFlowState = 1;
        gLevelTransitionRequested = 1;
        gCurrentLevelIndex = 0x3f;
        SND_PlaySoundNoPosition(0x44, 0xff);
        gAudioSoundEffectsPlaybackEnabled = gMenuMainStateFlag;
        gAudioVoiceEffectsPlaybackEnabled = gLevelObjectListEnd;
        if (gObjectTitleMusicPreviewPending)
            music_stop_unless_level_reuses_track(1);
        gAudioMusicPlaybackEnabled = gLevelLoadedObjectListEnd;
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x11]) {
        menu_select_item_and_reset_text_wave(gob, gob->gob_work2);
        GOB_UpdateWorkState(gob);
        SND_PlaySoundNoPosition(0x45, 0xff);
        gObjectOb212VoiceAnimationTimer = 0xd2;
        return;
    }
    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x12]) {
        menu_select_item_and_reset_text_wave(gob, gob->gob_work3);
        GOB_UpdateWorkState(gob);
        SND_PlaySoundNoPosition(0x45, 0xff);
        gObjectOb212VoiceAnimationTimer = 0xd2;
        return;
    }
    if (gob->gob_work5 == 1 && (reinterpret_cast<unsigned char *>(&gInputControllers)[0xf] ||
                                reinterpret_cast<unsigned char *>(&gInputControllers)[0x10])) {
        button = GOB_FindWithWork0(0x7b, gob->gob_work4);
        old = button->gob_work6;
        button->gob_work6 = 0;
        if (!old)
            button->gob_work6 = 1;
        SND_PlaySoundNoPosition(0x42, 0xff);
        if (button->gob_work0 == 2) {
            if (button->gob_work6 == 1)
                gMenuMainStateFlag = 1;
            else
                gMenuMainStateFlag = 0;
        } else if (button->gob_work0 == 6) {
            old = button->gob_work6;
            gLevelObjectListEnd = 1;
            if (old != 1)
                gLevelObjectListEnd = 0;
        }
        if (button->gob_work0 == 4) {
            if (button->gob_work6 == 1) {
                GOB_FindWithWork0(0x7b, 8);
                gLevelLoadedObjectListEnd = 1;
            } else
                gLevelLoadedObjectListEnd = 0;
        }
    } else if (gob->gob_work5 == 2) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0xf])
            delta = -1;
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x10])
            delta = 1;
        else {
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14]) {
                button = GOB_FindWithWork0(0x7b, 8);
                music = gLevelEntryMetadataTable[kTitleScreenEntries[button->gob_work6].value].rest[2];
                if (!gLevelMusicState) {
                    if (gMusicEnabled)
                        MUS_Stop();
                    MUS_QueuePlay(music);
                    old = button->gob_work6;
                    gObjectTitleMusicPreviewPending = 1;
                    gLevelMusicState = gLevelEntryMetadataTable[kTitleScreenEntries[old].value].rest[3];
                }
            }
            return;
        }
        button = GOB_FindWithWork0(0x7b, gob->gob_work4);
        button->gob_work6 += delta;
        if (button->gob_work6 < 0)
            button->gob_work6 = 0x13;
        else if (button->gob_work6 >= 0x14)
            button->gob_work6 = 0;
        SND_PlaySoundNoPosition(0x45, 0xff);
    } else if (gob->gob_work5 == 5) {
    } else if (gob->gob_work5 == 3) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13])
            key = &gObjectMenuButtonRemapKeys[8];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x14])
            key = &gObjectMenuButtonRemapKeys[7];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x15])
            key = &gObjectMenuButtonRemapKeys[6];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x18])
            key = &gObjectMenuButtonRemapKeys[5];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x17])
            key = &gObjectMenuButtonRemapKeys[4];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x1b])
            key = &gObjectMenuButtonRemapKeys[3];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x1d])
            key = &gObjectMenuButtonRemapKeys[2];
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x1c])
            key = &gObjectMenuButtonRemapKeys[1];
        else
            return;
        menu_assign_button_name(gob->gob_work4, key);
        SND_PlaySoundNoPosition(0x42, 0xff);
        gObjectOb212VoiceAnimationTimer = 0;
    }
}
}

// --- main_menu_object_controller_draw_section ---

extern "C" {

extern int gObjectMenuVoiceSituation;

void VFX_Reset(void);

void PrintWithFont(int x, int y, int a, int b, int c, int d, char *text, void *e);
void main_menu_object_controller_draw(GXObject *gob) {
    VoiceAnim *voiceAnimations;
    int situation;
    int x;
    int y;
    void *loadData;
    int group;
    int frame;
    voiceAnimations = gResultsVoiceAnimations;
    gob->gob_flags2 |= 0x1000000;
    if (gObjectOb212VoiceAnimationTimer >= 0xd2) {
        if (gob->gob_work5 != 3)
            situation = 0x14;
        else {
            switch (gob->gob_work4) {
            case 0xc:
            case 0x70:
                situation = (voiceAnimations[gob->gob_work6].value & 0x10000) ? 4 : 5;
                break;
            case 0xe:
                situation = 3;
                break;
            case 0x10:
                situation = 2;
                break;
            case 0x12:
                situation = 6;
                break;
            }
        }
        if (situation != gObjectMenuVoiceSituation) {
            VFX_Reset();
            gObjectMenuVoiceSituation = situation;
        }
        VSIT_PlayVoiceSituation(situation);
        VFX_Play(situation);
        gObjectOb212VoiceAnimationTimer = 0;
    } else
        gObjectOb212VoiceAnimationTimer++;
    group = gob->gob_currentFrameGroup;
    frame = gob->gob_currentFrameIndex;
    x = gob->gob_xpos;
    y = gob->gob_ypos;
    loadData = gob->load_data();
    gob->set_load_data(gScriptCurrentGlob);
    gob->gob_currentFrameGroup = voiceAnimations[gob->gob_work6].group;
    gob->gob_currentFrameIndex = voiceAnimations[gob->gob_work6].value >> 16;
    gob->gob_xpos = 0xff0000;
    gob->gob_ypos = 0xc80000;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    gob->set_load_data(loadData);
    gob->gob_currentFrameGroup = group;
    gob->gob_currentFrameIndex = frame;
    gob->gob_xpos = x;
    gob->gob_ypos = y;
    voiceAnimations[gob->gob_work6].value += voiceAnimations[gob->gob_work6].step;
    if (voiceAnimations[gob->gob_work6].limit < voiceAnimations[gob->gob_work6].value >> 16)
        voiceAnimations[gob->gob_work6].value = 0;
    PrintWithFont(gob->gob_xpos, gob->gob_ypos, 0x5a, 0, 0xd4, -1, gob->work_ptr_slot<char>(1), 0);
}
}

// --- main_menu_object_controller_init_section ---
extern "C" {

extern int gMusicEnabled;
extern int gLevelMusicState;

void main_menu_object_controller_init(GXObject *gob) {
    gObjectTitleMusicPreviewPending = 0;
    gLevelMainStateFlag = 0;
    gLevelTransitionRequested = 1;
    gob->gob_work6 = 0;
    for (auto &slot : gResultsVoiceAnimations)
        slot.value = 0;
    if (gLevelLoadedObjectListEnd)
        gob->gob_work6 = 1;
    else
        gob->gob_work6 = 0;
    gMusicEnabled = 1;
    gLevelMusicState = 0;
    gObjectOb212VoiceAnimationTimer = 0;
}
}
