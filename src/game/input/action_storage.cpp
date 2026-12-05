#include <cstddef>
#include "gex/game/input_api.h"

static_assert(offsetof(PadActions, just_pressed) == 0xf, "original edge action offset");
static_assert(offsetof(PadActions, direction) == 0x20, "original direction offset");

extern "C" {
PadActions gInputControllers;
unsigned int gInputActionButtonMasks[]{
    0x00000001, 0x00000002, 0x00000004, 0x00000008, 0x08000000, 0x04000000, 0x02000000, 0x00800000,
    0x00200000, 0x00400000, 0x01000000, 0x00800000, 0x00100000, 0x00040000, 0x00080000, 0xffffffff,
};
unsigned char gInputActionButtonBindings[]{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14};
unsigned char gPlayerDefaultActionButtonBindings[8];
extern const unsigned char kInputActionIndexByKeyInput[16]{0, 7, 3, 0, 1, 8, 2, 1, 5, 6, 4, 5, 0, 0, 0, 0};
int gInputActionBits;
int gInputSecondaryButtonState;
}
