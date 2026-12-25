#include "gex/engine/globals.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/unaligned.h"
extern "C" {
extern int gPlayerPaletteConversionFrame;

extern unsigned short gRezColours[4][4];
}

extern "C" void RezzifyPLUT(void *plut, VramPixelEncoding encoding) {
    auto *base = static_cast<unsigned char *>(plut) - 4;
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
    for (unsigned i = 0; i < 14; ++i) {
        const auto color = gRezColours[i / 4][i % 4];
        if (encoding == VramPixelEncoding::little_endian)
            gex::write_archive_half(base + 6 + i * 2, color);
        else
            gex::store_native_u16(base + 6 + i * 2, color);
    }
    gex::write_archive_half(base + 2, 0xffff);
}
