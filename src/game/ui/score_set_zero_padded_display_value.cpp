#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "gex/game/object.h"
extern "C" void *GOB_FindWithWork0(int objectType, int frame);

extern "C" void score_set_zero_padded_display_value(int frameIndex, int scoreValue) {
    char formattedValue[12];
    char *displayCursor;
    int digitCount;
    int displayWidth;

    GXObject *gob = static_cast<GXObject *>(GOB_FindWithWork0(0x7b, frameIndex));
    displayCursor = gob->work_ptr_slot<char>(1);
    digitCount = std::snprintf(formattedValue, sizeof(formattedValue), "%d", scoreValue);
    if (digitCount < 0 || digitCount >= static_cast<int>(sizeof(formattedValue))) {
        std::fputs("GEX score formatting failed\n", stderr);
        std::abort();
    }
    displayWidth = static_cast<int>(std::strlen(displayCursor));
    displayCursor += displayWidth;

    while (displayWidth > 0) {
        --displayCursor;
        if (digitCount != 0) {
            *displayCursor = formattedValue[digitCount - 1];
            digitCount--;
        } else {
            *displayCursor = '0';
        }
        displayWidth--;
    }
}
