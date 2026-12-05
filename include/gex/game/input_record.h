#pragma once

#include <stdint.h>

struct InputPlayback {
    int playing;
    void **callbacks;
    unsigned char *cursor;
    int repeatCount;
    unsigned int buttons;
    int extra;
};

struct InputRecord {
    int readerIndex;
    unsigned int currentButtons;
    unsigned int previousButtons;
    InputPlayback playback;
};

typedef struct BUTTON_RECORD {
    unsigned char buttonLeft;
    unsigned char buttonRight;
    unsigned char buttonUp;
    unsigned char buttonDown;
    unsigned char buttonA;
    unsigned char buttonB;
    unsigned char buttonC;
    unsigned char buttonX;
    unsigned char buttonL;
    unsigned char buttonR;
    unsigned char buttonStart;
    unsigned char unkB[4];
} BUTTON_RECORD;

typedef struct GXInputRecord {
    BUTTON_RECORD gxir_padButtons;
    BUTTON_RECORD gxir_padJustOnButtons;
    unsigned char _pad1e[2];
    int gxir_dValue;
} GXInputRecord;

static_assert(sizeof(BUTTON_RECORD) == 15, "BUTTON_RECORD must be 15 bytes");
static_assert(sizeof(GXInputRecord) == 36, "GXInputRecord must be 36 bytes");

extern "C" {
extern InputRecord *gInputRecords;
extern InputRecord gInputControllerRecordBuffers[2];
}
