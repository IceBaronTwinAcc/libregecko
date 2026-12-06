#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
extern "C" {

void InitPlayer(void);

void input_save_bindings_and_set_defaults(void);
GXObject *GOB_FindWithWork0(int, int);
void MainMenuControllerInit(GXObject *gex) {
    GXObject *start;
    GXObject *passwordObject;
    GXObject *exitObject;
    gLevelTransitionRequested = 1;
    gLevelMapSelectionInitialized = 0;
    gTitleScreenCheatProcessed = 0;
    gLevelMapDecorationEnabled = 0;
    gLevelMapPasswordRestoreMode = 0;
    memset(gPasswordEnter, 'A', 8);
    gPasswordEnter[8] = 0;
    InitPlayer();
    gex->gob_xpos = 0xfff60000;
    gex->gob_ypos = 0x01e00000;
    gex->gob_work7 = gGameFrameCounter;
    gLevelMapDecorationScrollPosition = 0x000a0000;
    gex->gob_work6 = 0;
    VSIT_PlayVoiceSituation(1);
    input_save_bindings_and_set_defaults();
    start = GOB_FindWithWork0(0x7b, 1);
    start->gob_work7 |= 1;
    start->set_work_ptr_slot(1, STRING_START);
    static char kStrMainMenuOptions[] = "Options";
    passwordObject = GOB_FindWithWork0(0x7b, 2);
    passwordObject->gob_work7 |= 1;
    passwordObject->set_work_ptr_slot(1, kStrMainMenuOptions);
    exitObject = GOB_FindWithWork0(0x7b, 3);
    exitObject->gob_work7 |= 1;
    exitObject->set_work_ptr_slot(1, STRING_EXIT);
    passwordObject->gob_work0 = 3;
    exitObject->gob_work0 = 2;
    start->gob_work2 = 2;
    start->gob_work3 = 3;
    passwordObject->gob_work2 = 1;
    passwordObject->gob_work3 = 2;
    exitObject->gob_work2 = 3;
    exitObject->gob_work3 = 1;
}
}