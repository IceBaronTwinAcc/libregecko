#include "cartridge.h"
#include "gex/game/retail_data.h"
#include "gex/game/globals.h"
#include "gex/game/settings.h"
#include "gex/game/player_api.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/font.h"
#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"
#include "gex/platform/timer.h"

#include <cstdio>
#include <cstdlib>

extern "C" {
bool jaguar_mount_assets();
volatile std::uint32_t jaguar_phase, jaguar_frames;
volatile std::uint32_t jaguar_restarts;
volatile std::uint32_t jaguar_frame_ms;
volatile std::int32_t jaguar_player_x, jaguar_player_y, jaguar_camera_x, jaguar_camera_y;
extern volatile std::uint32_t jaguar_heap_peak, jaguar_failure;
void graphics_reset_draw_packet_pool();
void DRAW_Init();
int idl_open_archive_file();
void gfx_initialize_render_surfaces();
void GXINP_InitPads();
void SND_Init();
void gfx_open_graphics(int);
void gfx_initialize_backdrop();
void graphics_reset_neutral_modulation();
void TXT_LoadFont(void *, void *, int);
void GOB_InitObjects();
void CLD_InitCollides();
void BLOC_OpenBlockSupport();
void InitPlayer();
int GX_Resolve();
void level_load_if_unloaded();
void graphics_clear_frame_and_reset_window_flag();
void M1_ExitLevel(void *);
void M1_FreeLevel();
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    gex::jaguar::initialize_hardware();
    jaguar_phase = 1;
    if (!jaguar_mount_assets()) {
        jaguar_failure = 0x101;
        std::fputs("Jaguar cartridge filesystem invalid\n", stderr);
        return 1;
    }
    gex::jaguar::initialize_silent_audio();
    gex::jaguar::initialize_renderer();
    if (!gex::load_retail_data_from_exe("GEX.exe")) {
        jaguar_failure = 0x102;
        return 1;
    }
    jaguar_phase = 2;
    graphics_reset_draw_packet_pool();
    DRAW_Init();
    gfx_initialize_render_surfaces();
    gex_settings_init();
    GXINP_InitPads();
    SND_Init();
    gfx_open_graphics(2);
    gfx_initialize_backdrop();
    idl_open_archive_file();
    gLevelGexTable = MEM_AllocMem(0x3800);
    graphics_reset_neutral_modulation();
    GexFont font;
    TXT_LoadFont(&font, gArchiveIdlDirectory, 1);
    GOB_InitObjects();
    CLD_InitCollides();
    gDRAMBlockSize = 68 * 8192;
    BLOC_OpenBlockSupport();
    InitPlayer();
    gCurrentLevelIndex = 0;
    gGameLevelFlowState = 1;
    jaguar_phase = 3;
    LoadGex();
    while (!GX_Resolve())
        ;
    while (!gGameMainLoopState) {
        jaguar_phase = 4;
        level_load_if_unloaded();
        M1_EnsureLevelLoaded();
        jaguar_phase = 5;
        gLevelObjectIntroRadius = 0xa00000;
        gLevelObjectIntroRemovalRadius = 0xc00000;
        M1_EnterLevel(gMainLevelState);
        graphics_clear_frame_and_reset_window_flag();
        jaguar_phase = 6;
        while (!gGameMainLoopState && gCurrentLevelIndex == 0) {
            const auto start = gex_milliseconds();
            if (!M1_PlayLevel(gMainLevelState))
                break;
            jaguar_frame_ms = gex_milliseconds() - start;
            if (gPlayerObject) {
                jaguar_player_x = gPlayerObject->gob_xpos;
                jaguar_player_y = gPlayerObject->gob_ypos;
            }
            jaguar_camera_x = gCameraXPosition;
            jaguar_camera_y = gCameraYPosition;
            jaguar_frames++;
        }
        if (gGameMainLoopState)
            break;
        jaguar_phase = 5;
        // This cartridge contains one level, not the hub or game-over sequence.
        gLevelTransitionRequested = 3;
        M1_ExitLevel(gMainLevelState);
        M1_FreeLevel();
        InitPlayer();
        gCurrentLevelIndex = gTransitionLevelId = 0;
        gCurrentLevelId = 0;
        gLevelStartDoorId = -1;
        gGameLevelFlowState = 1;
        ++jaguar_restarts;
    }
    std::fprintf(stderr, "Jaguar demo ended after %lu frames, heap top %lx\n",
                 static_cast<unsigned long>(jaguar_frames), static_cast<unsigned long>(jaguar_heap_peak));
    jaguar_phase = 7;
    for (;;)
        gex_sleep(1000);
}
