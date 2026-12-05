#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/level_api.h"
extern "C" {

extern "C" {
extern const char kLevelGoMapIndexAssertionFormat[];
}

extern "C" void M1_GoToMap() {
    int mapLevel;

    if (gCurrentLevelIsBonus != 0) {
        gLevelTransitionRequested = 1;
        gCurrentLevelIndex = gLevelM1ExitLevelStateValue;
    } else {
        mapLevel = (unsigned short)(gLevelEntryMetadataTable[gCurrentLevelIndex].info & 0xf) + 0x30;
        if (mapLevel < 0x31 || mapLevel > 0x36) {
            assert_fail(reinterpret_cast<const char *>(kLevelGoMapIndexAssertionFormat), mapLevel);
        }
        gCurrentLevelIndex = mapLevel;
    }
    gGameLevelFlowState = 1;
}
}
