#include <cstdint>

#include "gex/engine/archive_api.h"
#include "gex/game/gob.h"
#include "gex/game/player_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_record.h"
#include "gex/game/object.h"
#include "gex/engine/block_requests.h"
using CDIODirectory = gex::ArchiveDirectory;
struct SelectorEntry {
    const char *name;
    std::uint32_t level;
};
extern "C" {
extern const SelectorEntry *const gMenuLevelSelectNameTables[2];
extern const std::uint32_t gMenuLevelSelectItemCounts[2];
extern int gLevelMapVisibleLevelCount;
extern const char kStrMenuSelectScreenRecovered3[8];
extern const char kStrMenuSelectScreenRecovered2[24];
extern const char kStrMenuSelectScreen[28];
void music_stop_unless_level_reuses_track(int);
void draw_cache_clear(int);
int GX_Resolve(void);
void BLOC_WaitForBlocksToLoad(void);
void graphics_reset_neutral_modulation(void);
void GXINP_ReadPads(void);
void graphics_clear_frame_and_reset_window_flag(void);
void graphics_prepare_background_packets(int);
int TXT_PixelLength(char *);
void GFX_DrawRectHelper(int, int, int, int, int, int);
void TXT_DrawPrintFP(int, int, const char *, ...);
int UpdateTimer(void);
void CEL_DrawCels(int);
void pause_capture_backdrop(void);
void graphics_request_redraw(int);
void input_pump_while_game_frozen(void);
void GFX_Fade(int, int, int, int, int, int, int);
void pal_wait_for_fade(void);
}
extern "C" void DoLevelSelectScreen(void) {
    int running;
    unsigned short blink = 0;
    unsigned char *list;
    int done;
    int nextLevelIndex;
    CDIODirectory dir;
    unsigned char **blockBase;
    GXObject obj;
    const SelectorEntry *names;
    int i;
    int y;
    int count;
    names = gMenuLevelSelectNameTables[gLevelSelectScreenIndex];
    count = gMenuLevelSelectItemCounts[gLevelSelectScreenIndex];
    gCameraXPosition = 0;
    gCameraYPosition = 0;
    gLevelM1PlayLevelStateFlag = 0;
    gLevelM1PlayLevelStateFlagSlot3 = 0;
    music_stop_unless_level_reuses_track(1);
    memset(&obj, 0, sizeof(obj));
    draw_cache_clear(1);
    LoadGex();
    while (!GX_Resolve()) {
    }
    CDIO_OpenDirectory(gArchiveIdlDirectory, &dir, 3);
    BLOC_LoadBlocks(&dir, 1, &blockBase, &list);
    BLOC_WaitForBlocksToLoad();
    obj.set_load_data(GOB_ResolveLoadObject(blockBase, gex::archive_word(list)));
    obj.gob_flags2 |= 0x1000000;
    graphics_reset_neutral_modulation();
    do
        GXINP_ReadPads();
    while (reinterpret_cast<unsigned char *>(&gInputControllers)[0x0a]);
    done = 0;
    graphics_clear_frame_and_reset_window_flag();
    do {
        i = gLevelMapVisibleLevelCount - 4;
        if (i < 0)
            i = count - 1 + i;
        graphics_prepare_background_packets(0);
        GOB_DisplayObject(reinterpret_cast<GXObject *>(&obj));
        if (count - 2 < gLevelMapVisibleLevelCount)
            gLevelMapVisibleLevelCount = gLevelMapVisibleLevelCount - count + 1;
        nextLevelIndex = i + 4;
        if (nextLevelIndex >= count - 1)
            nextLevelIndex = nextLevelIndex - count + 1;
        nextLevelIndex = TXT_PixelLength(const_cast<char *>(names[nextLevelIndex].name));
        GFX_DrawRectHelper(0x180000, 0xab0000, nextLevelIndex + 0x1b0000, 0x90000, 0x7f00, 0x1f001f00);
        y = 0x8c0000;
        do {
            TXT_DrawPrintFP((unsigned)0x180000, y, kStrMenuSelectScreenRecovered3, i, names[i].name);
            i++;
            if (!names[i].name)
                i = 0;
            y += 0x80000;
        } while (y < 0xd40000);
        blink++;
        if ((blink & 7) < 5) {
            TXT_DrawPrintFP(0x5a0000, 0x200000, kStrMenuSelectScreenRecovered2);
            TXT_DrawPrintFP(0x5a0000, 0x280000, kStrMenuSelectScreen);
        }
        running = UpdateTimer();
        running |= gGraphicsRedrawRequested;
        CEL_DrawCels(running);
        if (gGraphicsRedrawRequested == 1) {
            pause_capture_backdrop();
            gGraphicsRedrawRequested++;
        }
        graphics_request_redraw(running);
        input_pump_while_game_frozen();
        GXINP_ReadPads();
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x05]) {
            done = 1;
            gGameLevelFlowState = 2;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x06] || gLevelCompletionState) {
            done = 1;
            gGameLevelFlowState = -1;
            gLevelCompletionState = 0;
            gLevelSelectReturnRequested = 0;
            gLevelSelectScreenIndex = 0;
            gTitleScreenCheatProcessed = 0;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x11]) {
            if (--gLevelMapVisibleLevelCount < 0)
                gLevelMapVisibleLevelCount = count - 2;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x0f]) {
            gLevelMapVisibleLevelCount -= 7;
            if (gLevelMapVisibleLevelCount < 0)
                gLevelMapVisibleLevelCount = count - 1 + gLevelMapVisibleLevelCount;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x12]) {
            gLevelMapVisibleLevelCount++;
            if (!names[gLevelMapVisibleLevelCount].name)
                gLevelMapVisibleLevelCount = 0;
        } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x10]) {
            gLevelMapVisibleLevelCount += 7;
            if (gLevelMapVisibleLevelCount > count - 2)
                gLevelMapVisibleLevelCount += 1 - count;
        }
    } while (!done && !gGameMainLoopState);
    GFX_Fade(2, 0, 0, 0, 0, 0, 0);
    pal_wait_for_fade();
    BLOC_FreeBlocks(blockBase);
    CDIO_CloseDirectory(&dir);
    gPlayerHitPointCount = 3;
    gPlayerMaxHitPoints = 3;
    gCurrentLevelIndex = names[gLevelMapVisibleLevelCount].level - 1;
}