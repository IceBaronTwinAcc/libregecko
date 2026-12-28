#pragma once

#include <cstddef>
#include <cstdint>

struct GXObject;

typedef struct GfxBuffer {
    int unk[5];
} GfxBuffer;

typedef struct GfxSurface {
    unsigned char unk0[0x16];
    unsigned char flag16;
    unsigned char flag17;
    unsigned char flag18;
    unsigned char unk19[0x43];
} GfxSurface;

struct RezNoiseState {
    volatile short cursor;
    short samples[255];
};

// Keep the 4-byte CLUT cache header immediately before the noise entries so
// -fdata-sections cannot separate them (select_tile_clean_one reads palette - 4).
struct RezNoisePalette {
    volatile int header;
    RezNoiseState noise;
};
static_assert(offsetof(RezNoisePalette, noise) == 4, "RezNoisePalette header must immediately precede noise");

extern "C" {
std::uint32_t gex_frame_midpoint(void);
extern void *gAviDeviceContext;
extern unsigned char gGraphicsDisplayViewports[2][0x14];
extern unsigned char gGraphicsDrawEnvironments[2][0x5c];
extern volatile unsigned gGraphicsFlushSuppressed;
extern unsigned int gGraphicsRezAnimationTint;
extern unsigned int gGraphicsRezOutFrameColors[];
extern RezNoisePalette gRezNoisePalette;
extern int gVideoAviCloseState;
extern unsigned int gVideoAviDeviceId;
extern void *gVideoAviWindowHandle;
extern int gVideoCooperativeModeState;
extern int gVideoStopCountdownState;
extern std::uint16_t *gPaletteDataPtr;
extern std::uint16_t *gFramebufferPtr;
extern int gRenderCameraOffsetX;
extern int *gTileDrawArenaEnd;
extern int *gTileDrawArenaStart;
extern int *gTileDrawPacketCursor;

extern int gGraphicsRenderMode;
extern int gGraphicsViewportWidth;
extern int gGraphicsTilePixelSize;
extern int gGraphicsViewportHeight;
extern int gGraphicsFramebufferWidth;
extern int gGraphicsFramebufferHeight;
void gex_renderer_set_viewport_width(int width);
void gex_renderer_begin_level_frame(int mapWidthFixed, int camXFixed, int minCamXFixed, int maxCamXFixed);
void gex_renderer_end_level_frame(void);
int gex_renderer_configured_width(int windowWidth, int windowHeight);
extern int gGraphicsGfxStateFlag;
extern int gGraphicsRedrawRequested;
extern int gGraphicsGraphicsFrameViewportInitializationStateFlag;
extern unsigned int gGraphicsActiveBufferIndex;
extern int gGraphicsTilesPointer;
extern int gGraphicsTilesStateFlagSlot2;
extern int gGraphicsTilesPointerSlot2;
extern int gGraphicsTilesStateValue;
extern int gGraphicsTilesTableSlot6;
extern int gGraphicsTilesStateValueSlot2;
extern int gGraphicsTilesTableSlot7;
extern int gGraphicsTilesPointerSlot3;
extern int gGraphicsTilesPointerSlot4;
extern int gGraphicsTilesPointerSlot5;
extern int gGraphicsTilesStateValueSlot3;
extern int *gGraphicsGraphicsQueueSpriteDrawPacketsTable;
extern int *gGraphicsGraphicsPrepareBackgroundPacketsPointer;
extern unsigned short gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag;
extern int *gDraw4Data;
extern int *gDrawunk4Data;

extern int gTileSourceX;
extern int gTileSourceY;
extern int gTileDestinationX;
extern int gTileDestinationY;
extern int gTileDrawHeight;
extern int gTileDrawWidth;
extern int gTileDrawColorRed;
extern int gTileDrawColorMode;
extern int gTileDrawColorGreen;
extern int gTileDrawColorBlue;
extern unsigned short *gGraphicsTilesTableSlot4;
extern unsigned short *volatile gTilePixelBufferPointer;
extern unsigned char *gTileSourcePalette;
extern int gTileRendererUnknownMode;
extern unsigned int gTilePixelBlueCache;
extern unsigned int gTilePixelGreenCache;
extern unsigned int gTilePixelRedCache;
extern unsigned short gPendingTileDrawEntries[512];
extern unsigned char gTileColorQuantizationTable[1024];
extern unsigned char gPaletteFadeInitialRed;
extern unsigned char gPaletteFadeInitialGreen;
extern unsigned char gPaletteFadeInitialBlue;
extern unsigned int gGraphicsGraphicsResolveSpriteModulationColorStateFlag;
extern int gObjectPalWaitFadeStateFlag;
extern int gPaletteFadeCurrentBlue;
extern int gPaletteFadeCurrentGreen;
extern int gPaletteFadeCurrentRed;
extern signed char gCelDrawBufferIndex;
extern int gCelDrawBuffers[2];
extern int *gGraphicsCelDrawBufferPointer;
extern unsigned char gGraphicsFrameRedrawPending;
extern short gGraphicsTilesStateFlagSlot3;
extern short gCameraPreviousFrameXPosition;
extern short gBackgroundPaletteBlendStart;
extern short gBackgroundPaletteBlendEnd;
extern int gFadeStepBlueFixed;
extern int gFadeStepGreenFixed;
extern int gFadeStepRedFixed;
extern int gFadeTargetBlueFixed;
extern int gFadeTargetGreenFixed;
extern int gFadeTargetRedFixed;
extern void *gCurrentPaletteData;
extern short gFontAtlasTexturePage;
extern char gFontAtlasUOffset;
extern char gFontAtlasVOffset;
extern void *gGraphicsTxtStateFlag;
extern std::uint32_t gGraphicsBackgroundPacketsReady;
extern std::uint32_t gGraphicsBackgroundPacketPool[263];

GfxBuffer *graphics_init_display_viewport(GfxBuffer *view, int x, int y, int width, int height);
GfxSurface *graphics_init_draw_environment(GfxSurface *surface, unsigned int x, unsigned int y, unsigned int width,
                                           unsigned int height);
void GFX_Flush(void);
void GFX_SetGraphicsInited(char initialized);
void *FNT_Load(void *idlFileHandle, int levelIndex);
void PrintWithFont(int x, int y, int drawStyle, int objectFrame, int glyphObjectType, int waveOffset, char *text,
                   GXObject *glyphObject);
void RezInDraw(GXObject *object);
void RezInObject(GXObject *object);
void RezOutAll(GXObject *object);
void RezOutDraw(GXObject *object);
void RezOutObject(GXObject *object);
void TXT_DrawPrint(char *text, int argument_1);
void TXT_DrawPrintP(int xpos, int ypos, char *text, int argument_3);
void graphics_draw_keyed_window_backdrop(void);
void *graphics_pass_through_buffer_index(void *bufferIndex);
void *graphics_present_and_invalidate_palette_cache(void *argument);
void graphics_swap_frame_buffers(void);
unsigned short graphics_pack_texture_page(unsigned int, unsigned int, unsigned int, unsigned int);
void tiles_queue_draw_mode_and_sprite(void *unused, int x, int y, int w, int h, unsigned int colour, unsigned int mode);
}

namespace gex {
void draw_alpha_rect(int x, int y, int width, int height, unsigned color, std::uint8_t opacity);
}
