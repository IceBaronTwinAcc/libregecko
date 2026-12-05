#include "gex/game/input_record.h"
extern "C" unsigned int FilterInputForJustOn(int controllerIndex, unsigned int currentButtons) {
    unsigned int previousButtons = gInputRecords[controllerIndex].previousButtons;
    gInputRecords[controllerIndex].previousButtons = currentButtons;
    return ~previousButtons & currentButtons;
}
