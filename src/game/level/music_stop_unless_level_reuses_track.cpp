#include "gex/engine/audio_api.h"
#include "gex/game/level_api.h"

extern "C" void music_stop_unless_level_reuses_track(int forceStop) {
    if (gLevelMusicLoadState) {
        const int levelMusic = gLevelEntryMetadataTable[gCurrentLevelIndex].rest[2];
        // Retain the active track across compatible level transitions to avoid restarting it.
        if (forceStop || levelMusic != gLevelMusicLoadState ||
            !(gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0x100)) {
            MUS_Stop();
            gLevelMusicLoadState = 0;
        }
    }
}
