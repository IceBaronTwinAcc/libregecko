#include "gex/engine/globals.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/script_api.h"

extern "C" {

extern void gfx_initialize_backdrop(void);
extern int GX_Resolve(void);
extern void level_load_if_unloaded(void);
extern void level_run_main_loop(void);
extern void M1_FreeLevel(void);
void level_run_and_release_if_needed(void) {
    if (!gScriptCurrentGlob) {
        gfx_initialize_backdrop();
        LoadGex();
        while (!GX_Resolve())
            ;
    }
    if (gLevelStartDoorId <= 0 || gCurrentLevelIndex != gLevelLoadedLevelIndex)
        level_load_if_unloaded();
    M1_EnsureLevelLoaded();
    level_run_main_loop();
    if (gLevelStartDoorId <= 0 || gCurrentLevelIndex != gLevelLoadedLevelIndex)
        M1_FreeLevel();
}
}
