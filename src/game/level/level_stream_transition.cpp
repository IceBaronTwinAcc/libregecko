#include "gex/game/globals.h"
#include "gex/game/level_entry.h"
#include "gex/game/level_state.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/platform/fs.h"

namespace {
void prefetch_main_level_sections(const gex::ArchiveDirectory *dir) {
    if (!dir || dir->mode != gex::ArchiveMode::PackedFile || !dir->handle || !dir->entries || dir->count < 2)
        return;
    const auto *entries = static_cast<const unsigned char *>(dir->entries);
    uint32_t min_off = UINT32_MAX;
    uint32_t max_end = 0;
    const uint32_t last = dir->count < 4 ? dir->count : 4u;
    for (uint32_t sec = 2; sec <= last; ++sec) {
        const auto *entry = entries + sec * gex::archive_entry_bytes;
        const uint32_t size = gex::archive_word(entry + 4);
        const uint32_t offset = gex::archive_word(entry + 8);
        if (size == 0)
            continue;
        if (offset < min_off)
            min_off = offset;
        if (offset + size > max_end)
            max_end = offset + size;
    }
    if (min_off < max_end)
        gex_cdio_prefetch_range(dir->handle, min_off, max_end - min_off);
}
} // namespace

extern "C" {
extern int gLevelStreamingActive;
extern int gTimerCurrentFrameCount;

void M1_FreeLevel(void);
void draw_cache_clear(int);
void M1_OpenLevelDirs(void);
void level_load_if_unloaded(void);
void graphics_clear_frame_and_reset_window_flag(void);
void M1_ExitLevel(void *);
void level_stream_transition(void) {
    M1_FreeLevel();
    if (gLevelStreamingActive && (gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0x40)) {
        draw_cache_clear(0);
        M1_OpenLevelDirs();
        gLevelM1ExitLevelStateFlag = 1;
        M1_IsLoadingMapLevel = 1;
        m1_load_level(gLevelDir, gTransitionLevelState, 5);
        while (!gTransitionLevelState->map)
            ;
        M1_ResolveMap(gTransitionLevelState);
        M1_IsLoadingMapLevel = 0;
    }
    level_load_if_unloaded();
    if (gLevelM1ExitLevelStateFlag) {
        gLevelObjectIntroRadius = 0xa00000;
        gLevelObjectIntroRemovalRadius = 0xc00000;
        M1_EnterLevel(gTransitionLevelState);
        gLevelMainStateFlag = 1;
        gLevelTransitionRequested = 1;
        graphics_clear_frame_and_reset_window_flag();
        prefetch_main_level_sections(gLevelDir);
        gTimerCurrentFrameCount = 0;
        while (M1_PlayLevel(gTransitionLevelState) && !reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] &&
               !reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] &&
               !reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] && !gGameMainLoopState)
            ;
        M1_ExitLevel(gTransitionLevelState);
    }
    while (!M1_StreamLevel(gMainLevelState))
        ;
    gTimerCurrentFrameCount = 0;
    if (gLevelM1ExitLevelStateFlag) {
        M1_UnloadLevel(gTransitionLevelState);
        gLevelM1ExitLevelStateFlag = 0;
    }
    gGameLevelFlowState = 1;
    draw_cache_clear(0);
}
}