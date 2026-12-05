#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/types.h"
#include "gex/game/globals.h"
#include "gex/engine/globals.h"

// --- check_idle ---
extern "C" {
typedef void (*voidfunc)();

extern "C" int video_get_frame_timing_value();

extern "C" {
extern int gInputPreviousReadFrame;
}
extern "C" {
extern int gInputReadPending;
}
extern "C" {
extern voidfunc gInputPreReadCallback;
}
extern "C" {
extern unsigned int gInputRepeatDelayFrames;
}
extern "C" {
extern voidfunc gInputPostReadCallback;
}
extern "C" {
extern int gInputRepeatSuppressed;
}

extern "C" void CheckIdle(int hasInput) {
    int currentTime;

    if (hasInput != 0) {
        gInputPreviousReadFrame = video_get_frame_timing_value();
        if (gInputReadPending != 0 && gInputPreReadCallback != (voidfunc)0) {
            gInputPreReadCallback();
        }
        gInputReadPending = 0;
        return;
    }
    if (gInputReadPending != 0) {
        currentTime = video_get_frame_timing_value();
        if (gInputRepeatDelayFrames < (unsigned int)(currentTime - gInputPreviousReadFrame)) {
            if (gInputPostReadCallback != (voidfunc)0 && (gInputRepeatSuppressed == 0 || gInputReadPending == 0)) {
                gInputPostReadCallback();
            }
            gInputReadPending = 1;
        }
    }
}
}

// --- check_input_codes ---
extern "C" {

void CheckInputCodes(void) {
    if ((u32)gCurrentLevelIndex == 0x44 || gCurrentLevelIsBonus)
        return;
    switch (gCurrentCheatCode) {
    case 2:
        gCurrentCheatCode = 0xb;
        gPlayerDeathTransitionPending = 1;
        gPlayerExtraLifeCount = 99;
        break;
    case 3:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 5;
        break;
    case 4:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 4;
        break;
    case 5:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 6;
        break;
    case 6:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 2;
        break;
    case 7:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 8;
        break;
    case 8:
        gCurrentCheatCode = 0xb;
        gPlayerInvincibilityCheatEnabled = 1;
        break;
    }
}
}
