#include "gex/engine/archive_file.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/game/pause_menu.h"
#include "gex/engine/sound_worker.h"
#include "gex/engine/font.h"

#include "gex/engine/globals.h"

// --- gex_advance_frame_toward_target ---
extern "C" {
int GEX_AdvanceFrameTowardTarget(GXObject *gob) {
    if (gob->gob_work3 > gob->gob_work0) {
        gob->gob_work0 += 0x40000;
        if (gob->gob_work3 <= gob->gob_work0) {
            gob->gob_work0 = gob->gob_work3;
            return 1;
        }
    } else if (gob->gob_work3 < gob->gob_work0) {
        gob->gob_work0 -= 0x40000;
        if (gob->gob_work3 >= gob->gob_work0) {
            gob->gob_work0 = gob->gob_work3;
            return 1;
        }
    } else
        return 1;
    return 0;
}
}

// --- gex_run ---
extern "C" {
void DRAW_Init();
void draw_cache_clear(int);
void game_run_noop_hook();
void SND_Init();
void gfx_open_graphics(int);
void gfx_initialize_backdrop();
int idl_open_archive_file();
void *MEM_AllocMem(int);
void graphics_reset_neutral_modulation();
void TXT_LoadFont(void *, void *, int);
void GOB_InitObjects();
void CLD_InitCollides();
void BLOC_OpenBlockSupport();
void InitPlayer();
void GEX_RunGameLoop();
void level_release_loaded_data_blocks();
void BLOC_CloseBlockSupport();
void TXT_UnloadFont(void *);
void CDIO_CloseFileSystem();
void gfx_close_graphics();
void SND_DeInit();
void MEM_DeInit();
void GEX_Run() {
    GexFont loadedLevel;
    DRAW_Init();
    game_run_noop_hook();
    SND_Init();
    gex::start_sound_worker();
    gfx_open_graphics(2);
    gfx_initialize_backdrop();
    idl_open_archive_file();
    gLevelGexTable = MEM_AllocMem(0x3800);
    graphics_reset_neutral_modulation();
    TXT_LoadFont(&loadedLevel, gArchiveIdlDirectory, 1);
    GOB_InitObjects();
    CLD_InitCollides();
    BLOC_OpenBlockSupport();
    InitPlayer();
    GEX_RunGameLoop();
    gex::stop_sound_worker();
    draw_cache_clear(1);
    gex::menu::release_pause_font();
    level_release_loaded_data_blocks();
    BLOC_CloseBlockSupport();
    TXT_UnloadFont(&loadedLevel);
    CDIO_CloseFileSystem();
    gfx_close_graphics();
    SND_DeInit();
    MEM_DeInit();
}
}

// --- gex_run_game_loop ---
extern "C" {

void DoLevelSelectScreen(void);
void level_run_and_release_if_needed(void);
void level_stream_transition(void);
void M1_GameLoop(void);
void music_stop_unless_level_reuses_track(int stop);
void GEX_RunGameLoop(void) {
    int32_t quit;
    int savedLevel;
    quit = 0;
    while (!gGameMainLoopState) {
        switch (gGameLevelFlowState) {
        case 0:
            DoLevelSelectScreen();
            break;
        case 1:
            level_run_and_release_if_needed();
            break;
        case 2:
            level_stream_transition();
            break;
        case 4:
            M1_GameLoop();
            break;
        case 5:
            savedLevel = gCurrentLevelIndex;
            gCurrentLevelIndex = 0x44;
            level_run_and_release_if_needed();
            gCurrentLevelIndex = savedLevel;
        case 3:
            gGameLevelFlowState = 1;
            break;
        default:
            quit = 1;
            break;
        }
        if (quit)
            break;
    }
    music_stop_unless_level_reuses_track(1);
}
}
