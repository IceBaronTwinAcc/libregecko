#include "gex/game/globals.h"
extern "C" {
int INPUT_GetActiveKeys();
extern unsigned int gInputPcTranslateBitsStateFlag;
extern unsigned int gInputPcTranslateBitsStateValue;

int PCTranslateBits(int translationMode, unsigned int inputMask, unsigned int *currentInputBits) {
    unsigned int keyInput = INPUT_GetActiveKeys();
    gInputPcTranslateBitsStateFlag = 0;
    if (keyInput & 0x1000u)
        gInputPcTranslateBitsStateFlag = 0x40000000u;
    if (keyInput & 0x4000u)
        gInputPcTranslateBitsStateFlag |= 0x80000000u;
    if (keyInput & 0x8000u)
        gInputPcTranslateBitsStateFlag |= 0x10000000u;
    if (keyInput & 0x2000u)
        gInputPcTranslateBitsStateFlag |= 0x20000000u;
    if (keyInput & 0x80u)
        gInputPcTranslateBitsStateFlag |= 0x08000000u;
    if (keyInput & 0x40u)
        gInputPcTranslateBitsStateFlag |= 0x04000000u;
    if (keyInput & 0x10u)
        gInputPcTranslateBitsStateFlag |= 0x00100000u;
    if (keyInput & 0x20u)
        gInputPcTranslateBitsStateFlag |= 0x02000000u;
    if (keyInput & 0x800u)
        gInputPcTranslateBitsStateFlag |= 0x01000000u;
    if (keyInput & 0x100u)
        gInputPcTranslateBitsStateFlag |= 0x00800000u;
    if (keyInput & 8u)
        gInputPcTranslateBitsStateFlag |= 0x00400000u;
    if (keyInput & 4u)
        gInputPcTranslateBitsStateFlag |= 0x00200000u;
    if (keyInput & 2u)
        gInputPcTranslateBitsStateFlag |= 0x00080000u;
    if (keyInput & 1u)
        gInputPcTranslateBitsStateFlag |= 0x00040000u;
    gInputPcTranslateBitsStateValue |= gInputPcTranslateBitsStateFlag;
    if (translationMode > 1) {
        *currentInputBits = 0;
        return 1;
    }
    *currentInputBits = gInputPcTranslateBitsStateFlag;
    return 1;
}
}