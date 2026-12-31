#pragma once

#include "gex/game/globals.h"
#include "gex/game/input_record.h"
#include "gex/game/input_remap.h"

namespace {
struct PadActions {
    unsigned char held[15];
    unsigned char just_pressed[15];
    alignas(4) int direction;
};
} // namespace

extern "C" {
void CheckIdle(int hasInput);
void PlayRecording(InputPlayback *playbackState);
extern const unsigned char kInputActionIndexByKeyInput[16];
extern unsigned char gInputCharacterCode;
extern PadActions gInputControllers;
}
