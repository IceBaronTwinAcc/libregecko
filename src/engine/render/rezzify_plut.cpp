#include "gex/engine/globals.h"
extern "C" {
extern int gPlayerPaletteConversionFrame;

extern unsigned short gRezColours[4][4];
}

extern "C" void RezzifyPLUT(unsigned short *plut) {
    unsigned char *base = (unsigned char *)plut - 4;
    if (gPlayerPaletteConversionFrame != gGameFrameCounter) {
        unsigned short t;
        gPlayerPaletteConversionFrame = gGameFrameCounter;
        t = gRezColours[0][0];
        gRezColours[0][0] = gRezColours[0][1];
        gRezColours[0][1] = gRezColours[0][2];
        gRezColours[0][2] = gRezColours[0][3];
        gRezColours[0][3] = t;
        t = gRezColours[1][0];
        gRezColours[1][0] = gRezColours[1][1];
        gRezColours[1][1] = gRezColours[1][2];
        gRezColours[1][2] = gRezColours[1][3];
        gRezColours[1][3] = t;
        t = gRezColours[2][0];
        gRezColours[2][0] = gRezColours[2][1];
        gRezColours[2][1] = gRezColours[2][2];
        gRezColours[2][2] = gRezColours[2][3];
        gRezColours[2][3] = t;
        t = gRezColours[3][0];
        gRezColours[3][0] = gRezColours[3][1];
        gRezColours[3][1] = gRezColours[3][2];
        gRezColours[3][2] = gRezColours[3][3];
        gRezColours[3][3] = t;
    }
    __builtin_memcpy(base + 6, gRezColours, 14 * sizeof(unsigned short));
    *(unsigned short *)(base + 2) = 0xffff;
}
