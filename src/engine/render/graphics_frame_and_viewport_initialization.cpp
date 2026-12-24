#include "gex/engine/render_api.h"
#include "gex/platform/renderer.h"
#include "gex/types.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/draw_environment.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/archive_file.h"
#include <cstring>
#include "gex/game/globals.h"

// --- graphics_clear_frame_and_reset_window_flag ---
extern "C" {

void graphics_clear_frame_and_reset_window_flag() {
    gGraphicsGfxStateFlag = 0;
    if (gex_renderer_uses_direct_submission()) {
        gex_renderer_begin_frame();
        return;
    }
    const unsigned width = gGraphicsFramebufferWidth > 320 ? static_cast<unsigned>(gGraphicsFramebufferWidth) : 320u;
    unsigned char *framebufferRow = (unsigned char *)gFramebufferPtr;
    int i = 240;
    do {
        memset(framebufferRow, 0, width * sizeof(*gFramebufferPtr));
        framebufferRow += 2048;
    } while (--i);
}
}

// --- graphics_clear_frame_unless_frozen ---
extern "C" {

void graphics_clear_frame_unless_frozen() {
    if (gGraphicsRedrawRequested == 1)
        return;
    if (gex_renderer_uses_direct_submission()) {
        gex_renderer_clear_framebuffer();
        return;
    }
    const unsigned width = gGraphicsFramebufferWidth > 320 ? static_cast<unsigned>(gGraphicsFramebufferWidth) : 320u;
    s32 rowOffset = 0;
    do {
        memset((u8 *)gFramebufferPtr + rowOffset, 0, width * sizeof(*gFramebufferPtr));
    } while ((rowOffset += 0x800) != 0x78000);
}
}

// --- graphics_compute_sprite_transform ---
extern "C" {
#define ANG (rotationAngle >> 16)
#define CA (ANG + 64)
#define Q(b)                                                                                                           \
    ((b) > 128 ? -(((b) - 128) > 64 ? gex::quarter_sine(256, -(b)) : gex::quarter_sine(-128, (b)))                     \
               : ((b) > 64 ? gex::quarter_sine(128, -(b)) : gex::quarter_sine(0, (b))))
void flashing_graphics_inner_two(int *xComponent, int *yComponent, int rotationAngle) {
    int yValue, rotationSin, absX, absCos, absY, absSin, rotationCos;
    int xValue, cosFraction, sinFraction, yFraction;
    int rotatedX, cosHighTerm, xHigh, sinHighTerm, yHigh, rotatedY;
    rotationSin = ANG < 0 ? -(-ANG > 256 ? Q((-ANG) % 256) : Q(-ANG)) : (ANG > 256 ? Q(ANG % 256) : Q(ANG));
    rotationCos =
        CA < 0 ? -(-CA > 256
                       ? Q((-CA) % 256)
                       : (-CA > 128 ? -((-CA - 128) > 64 ? gex::quarter_sine(320, ANG) : gex::quarter_sine(-192, -ANG))
                                    : (-CA > 64 ? gex::quarter_sine(192, ANG) : gex::quarter_sine(-64, -ANG))))
               : (CA > 256 ? Q(CA % 256)
                           : (CA > 128 ? -((CA - 128) > 64 ? gex::quarter_sine(192, -ANG) : gex::quarter_sine(-64, ANG))
                                       : (CA > 64 ? gex::quarter_sine(64, -ANG) : gex::quarter_sine(64, ANG))));
    xValue = *xComponent;
    absX = (xValue ^ (xValue >> 31)) - (xValue >> 31);
    absCos = (rotationCos ^ (rotationCos >> 31)) - (rotationCos >> 31);
    cosFraction = absCos & 0xffff;
    cosHighTerm = cosFraction + (absCos & 0xffff0000);
    xHigh = absX >> 16;
    absX &= 0xffff;
    rotatedX = ((cosFraction * absX) >> 16) + cosHighTerm * xHigh + (absCos >> 16) * absX;
    if ((xValue > 0) != (rotationCos > 0))
        rotatedX = -rotatedX;
    yValue = *yComponent;
    absY = (yValue ^ (yValue >> 31)) - (yValue >> 31);
    absSin = (rotationSin ^ (rotationSin >> 31)) - (rotationSin >> 31);
    sinFraction = absSin & 0xffff;
    sinHighTerm = (absSin & 0xffff0000) + sinFraction;
    yFraction = absY & 0xffff;
    yHigh = absY >> 16;
    rotatedY = (absSin >> 16) * yFraction + ((sinFraction * yFraction) >> 16) + sinHighTerm * yHigh;
    if ((rotationSin > 0) == (yValue > 0))
        rotatedY = -rotatedY;
    cosHighTerm = ((cosFraction * yFraction) >> 16) + cosHighTerm * yHigh + (absCos >> 16) * yFraction;
    if ((yValue > 0) != (rotationCos > 0))
        cosHighTerm = -cosHighTerm;
    xHigh = ((sinFraction * absX) >> 16) + sinHighTerm * xHigh + (absSin >> 16) * absX;
    if ((rotationSin > 0) != (xValue > 0))
        xHigh = -xHigh;
    *xComponent = rotatedX + rotatedY;
    *yComponent = cosHighTerm + xHigh;
}
}

// --- graphics_fill_vram_rectangle ---
struct GraphicsFillRect {
    short x;
    short y;
    short width;
    short height;
};

extern "C" int open_graphics(GraphicsFillRect *rect, unsigned char red, unsigned char green, unsigned char blue) {
    if (gex_renderer_uses_direct_submission())
        return 1;
    unsigned short color = (unsigned short)((((blue & 0xf8) << 5 | (green & 0xf8)) << 2) | (red >> 3));
    unsigned short *pixels = gPaletteDataPtr;
    pixels += rect->y * 0x400 + (int)rect->x;
    int stride = 0x400 - rect->width;
    int height = rect->height;
    if (height != 0) {
        do {
            unsigned int count = (unsigned int)rect->width;
            if (count != 0) {
                unsigned int pair = ((unsigned int)color << 16) | color;
                unsigned int *d = (unsigned int *)pixels;
                for (unsigned int i = count >> 1; i != 0; i--) {
                    *d++ = pair;
                }
                if (count & 1) {
                    *(unsigned short *)d = color;
                }
            }
            pixels += (int)rect->width + stride;
            height--;
        } while (height != 0);
    }
    return 1;
}

// --- graphics_generate_tv_static ---
extern "C" {
extern uint32_t gGraphicsViewportCount;

extern uint32_t *gGraphicsFrameBufferPointers[];
}

extern "C" void graphics_generate_tv_static(void) {
    auto *staticValues = reinterpret_cast<unsigned char *>(gGraphicsBackgroundPacketPool) + 0x1c;
    int remainingCount = 0x200;
    do {
        gex::write_archive_half(staticValues, static_cast<unsigned short>(gGraphicsViewportCount));
        staticValues += 2;
        gGraphicsViewportCount = (gGraphicsViewportCount * 0x7d) % 0x2aaaab;
        remainingCount--;
    } while (remainingCount != 0);
    gGraphicsBackgroundPacketsReady = 1;
    gex::write_archive_half(reinterpret_cast<unsigned char *>(gGraphicsBackgroundPacketPool) + 0x12, 0xffff);
    gCurrentPaletteData =
        reinterpret_cast<unsigned char *>(gGraphicsFrameBufferPointers[gGraphicsM1EnterLevelStateFlag]) + 4;
}

// --- graphics_init_display_viewport ---
typedef struct ViewportRect16 {
    unsigned short x, y, w, h;
} ViewportRect16;
typedef struct ViewPort {
    ViewportRect16 area;
    ViewportRect16 screen;
    int unk10;
} ViewPort;
extern "C" {
GfxBuffer *graphics_init_display_viewport(GfxBuffer *view, int x, int y, int w, int h) {
    auto *viewport = reinterpret_cast<ViewPort *>(view);
    memset(view, 0, 20);
    viewport->area.x = x & 0x3ff;
    viewport->screen.w = 0x100;
    viewport->area.y = y & 0x1ff;
    viewport->area.w = w;
    viewport->area.h = h;
    viewport->screen.h = 0xf0;
    return view;
}
}

// --- graphics_init_draw_environment ---
extern "C" GfxSurface *graphics_init_draw_environment(GfxSurface *drawEnvironment, unsigned int x, unsigned int y,
                                                       unsigned int width, unsigned int height) {
    auto *environment = reinterpret_cast<DrawEnvironment *>(drawEnvironment);
    int *environmentCursor = reinterpret_cast<int *>(drawEnvironment);
    for (int i = 0x17; i != 0; i--) {
        *environmentCursor++ = 0;
    }
    environment->x0 = static_cast<unsigned short>(x & 0x3ff);
    environment->y0 = static_cast<unsigned short>(y & 0x1ff);
    environment->width = static_cast<unsigned short>(width);
    environment->height = static_cast<unsigned short>(height);
    environment->x1 = static_cast<unsigned short>(x & 0x3ff);
    environment->y1 = static_cast<unsigned short>(y & 0x1ff);
    unsigned short r = graphics_pack_texture_page(0, 0, 0x280, 0);
    environment->texture_page = r;
    environment->dfe = 1;
    environment->dtd = 1;
    return drawEnvironment;
}

// --- graphics_init_success_stub ---
extern "C" {
extern "C" unsigned int graphics_init_success_stub(void) {
    return 1;
}
}

// --- graphics_init_vram_and_modulation_table ---
extern "C" int graphics_init_vram_and_modulation_table(void) {
    if (!gex_renderer_uses_direct_submission()) {
        std::memset(gPaletteDataPtr, 0, 0x80000 * sizeof(*gPaletteDataPtr));
        if (gFramebufferPtr != gPaletteDataPtr)
            std::memset(gFramebufferPtr, 0, 0x80000 * sizeof(*gFramebufferPtr));
    }

    gTilePixelBlueCache = -1;
    gTilePixelGreenCache = -1;
    gTilePixelRedCache = -1;
    gTileRendererUnknownMode = -1;

    unsigned short *drawPointerCursor = gPendingTileDrawEntries;
    for (int m = 0x200; m != 0; m--) {
        *drawPointerCursor++ = 0;
    }

    unsigned int modulationIndex = 0;
    do {
        int modulationValue = (int)(modulationIndex & 0x1f) * ((int)modulationIndex >> 5);
        modulationValue = modulationValue / 16;
        if (modulationValue >= 0x20)
            modulationValue = 0x1f;
        if (modulationValue < 0)
            modulationValue = 0;
        gTileColorQuantizationTable[modulationIndex] = (unsigned char)modulationValue;
        modulationIndex++;
    } while (modulationIndex != 0x400);

    return 1;
}

// --- graphics_open_noop_probe ---
extern "C" {
extern "C" unsigned int graphics_open_noop_probe(void) {
    return 0;
}
}

// --- graphics_pack_texture_page ---
extern "C" unsigned short graphics_pack_texture_page(unsigned int textureDepth, unsigned int blendMode,
                                                     unsigned int pageX, unsigned int pageY) {
    unsigned short v = (((unsigned short)textureDepth & 3) << 2) | ((unsigned short)blendMode & 3);
    v = (v << 5) | ((unsigned short)(pageY >> 4) & 0x10);
    v = v | ((unsigned short)(pageX >> 6) & 0xf);
    return v;
}

// --- graphics_pass_through_buffer_index ---
extern "C" {
extern "C" void *graphics_pass_through_buffer_index(void *bufferIndex) {
    return bufferIndex;
}
}

// --- graphics_present_and_invalidate_palette_cache ---
extern "C" {
extern "C" void *graphics_present_and_invalidate_palette_cache(void *frameBuffer) {
    gGraphicsGraphicsFrameViewportInitializationStateFlag = 0;
    gTilePixelBlueCache = -1;
    gTilePixelGreenCache = -1;
    gTilePixelRedCache = -1;
    gTileRendererUnknownMode = -1;
    GFX_Flush();
    return frameBuffer;
}
}

// --- graphics_request_redraw ---
extern "C" {
extern "C" void graphics_request_redraw(int swapBuffers) {
    if (swapBuffers)
        graphics_swap_frame_buffers();

    gGraphicsFrameRedrawPending = 1;
}
}
