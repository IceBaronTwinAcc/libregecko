#include "gex/types.h"
#include "gex/game/input_record.h"

extern "C" {
extern s32 gAnalogDirectionValues[];
s32 ReadAnalogValue(s32 player, s32 axis) {
    switch (axis) {
    case 0: {
        u32 buttons = gInputRecords[player].currentButtons;
        s32 negative = (s32)(buttons << 31);
        negative >>= 31;
        u32 positive = buttons & 2;
        positive >>= 1;
        s32 direction = -(s32)(-negative - positive);
        return gAnalogDirectionValues[direction];
    }
    case 1: {
        u32 buttons = gInputRecords[player].currentButtons;
        u32 positive = buttons & 8;
        positive >>= 3;
        s32 negative = (s32)(buttons << 29);
        negative >>= 31;
        s32 direction = -(s32)(-negative - positive);
        return gAnalogDirectionValues[direction];
    }
    default:
        return 0;
    }
}
}
