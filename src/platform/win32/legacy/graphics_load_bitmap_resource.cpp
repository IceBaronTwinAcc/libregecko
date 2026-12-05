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
extern "C" {
GEX_WINIMPORT HANDLE GEX_WINAPI LoadResource(HANDLE module, HANDLE resource);
GEX_WINIMPORT void *GEX_WINAPI LockResource(HANDLE data);
GEX_WINIMPORT int GEX_WINAPI FreeResource(HANDLE data);
GEX_WINIMPORT HANDLE GEX_WINAPI GetDC(HANDLE window);
GEX_WINIMPORT HANDLE GEX_WINAPI FindResourceA(HANDLE module, const char *name, const char *type);
GEX_WINIMPORT int GEX_WINAPI ReleaseDC(HANDLE window, HANDLE dc);
GEX_WINIMPORT HANDLE GEX_WINAPI SelectPalette(HANDLE dc, HANDLE palette, int background);
GEX_WINIMPORT unsigned int GEX_WINAPI RealizePalette(HANDLE dc);
GEX_WINIMPORT HANDLE GEX_WINAPI CreateDIBitmap(HANDLE dc, BITMAPINFOHEADER *header, unsigned long init,
    const void *bits, BITMAPINFOHEADER *info, unsigned int usage);
HANDLE graphics_create_dib_palette(BITMAPINFOHEADER *info, int *colors);
HANDLE graphics_load_bitmap_resource(HANDLE module, const char *name, HANDLE *palette)
{
    HANDLE bitmap;
    HANDLE resource;
    HANDLE data;
    BITMAPINFOHEADER *info;
    HANDLE dc;
    int colors;
    bitmap = 0;
    resource = FindResourceA(module, name, (const char *)2);
    if (resource) {
        data = LoadResource(module, resource);
        info = (BITMAPINFOHEADER *)LockResource(data);
        dc = GetDC(0);
        if ((*palette = graphics_create_dib_palette(info, &colors)) != 0) {
            SelectPalette(dc, *palette, 0);
            RealizePalette(dc);
        }
        bitmap = CreateDIBitmap(dc, info, 4, (char *)info + info->biSize + colors * 4, info, 0);
        ReleaseDC(0, dc);
        FreeResource(data);
    }
    return bitmap;
}
}
