#include "gex/engine/quarter_sine.h"

typedef void *HANDLE;
typedef struct BITMAPINFOHEADER {
    unsigned long biSize;
    long biWidth;
    long biHeight;
    unsigned short biPlanes;
    unsigned short biBitCount;
    unsigned long biCompression;
    unsigned long biSizeImage;
    long biXPelsPerMeter;
    long biYPelsPerMeter;
    unsigned long biClrUsed;
    unsigned long biClrImportant;
} BITMAPINFOHEADER;
typedef struct RGBQUAD { unsigned char rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct BITMAPINFO { BITMAPINFOHEADER bmiHeader; RGBQUAD bmiColors[1]; } BITMAPINFO;
typedef struct PALETTEENTRY { unsigned char peRed, peGreen, peBlue, peFlags; } PALETTEENTRY;
typedef struct LOGPALETTE { unsigned short palVersion; unsigned short palNumEntries; PALETTEENTRY palPalEntry[1]; } LOGPALETTE;
extern "C" {
extern int decl_pad_0;
extern int decl_pad_1;
extern int decl_pad_2;
extern int decl_pad_3;
extern int decl_pad_4;
extern int decl_pad_5;
GEX_WINIMPORT HANDLE GEX_WINAPI GlobalAlloc(unsigned int flags, unsigned long bytes);
GEX_WINIMPORT void *GEX_WINAPI GlobalLock(HANDLE memory);
GEX_WINIMPORT int GEX_WINAPI GlobalUnlock(HANDLE memory);
GEX_WINIMPORT HANDLE GEX_WINAPI GlobalFree(HANDLE memory);
GEX_WINIMPORT HANDLE GEX_WINAPI CreatePalette(const LOGPALETTE *palette);
// Rejudge retained body after PE-verified import alias update.
HANDLE graphics_create_dib_palette(BITMAPINFO *info, int *colors)
{
    HANDLE palette;
    HANDLE memory;
    LOGPALETTE *logical;
    int i;
    palette = 0;
    if (info->bmiHeader.biBitCount <= 8)
        *colors = 1 << info->bmiHeader.biBitCount;
    else
        *colors = 0;
    if (*colors) {
        memory = GlobalAlloc(0x42, *colors * 4 + 8);
        logical = (LOGPALETTE *)GlobalLock(memory);
        logical->palVersion = 0x300;
        logical->palNumEntries = (unsigned short)*colors;
        for (i = 0; i < *colors; i++) {
            logical->palPalEntry[i].peRed = info->bmiColors[i].rgbRed;
            logical->palPalEntry[i].peGreen = info->bmiColors[i].rgbGreen;
            logical->palPalEntry[i].peBlue = info->bmiColors[i].rgbBlue;
            logical->palPalEntry[i].peFlags = 0;
        }
        palette = CreatePalette(logical);
        GlobalUnlock(memory);
        GlobalFree(memory);
    }
    return palette;
}
}


