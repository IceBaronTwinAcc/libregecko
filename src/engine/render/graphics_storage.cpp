#include "gex/engine/render_api.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/vram_uploads.h"
#include "gex/game/settings.h"

extern "C" {
short gBackgroundPaletteBlendStart, gBackgroundPaletteBlendEnd;
}

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" const int gTrigTable[] = {
    0,     1608,  3215,  4821,  6423,  8022,  9616,  11204, 12785, 14359, 15923, 17479, 19024,
    20557, 22078, 23586, 25079, 26557, 28020, 29465, 30893, 32302, 33692, 35061, 36409, 37736,
    39039, 40319, 41575, 42806, 44011, 45189, 46340, 47464, 48558, 49624, 50660, 51665, 52639,
    53581, 54491, 55368, 56212, 57022, 57797, 58538, 59243, 59913, 60547, 61144, 61705, 62228,
    62714, 63162, 63571, 63943, 64276, 64571, 64826, 65043, 65220, 65358, 65457, 65516, 65536,
};

namespace gex {

#ifndef GEX_NO_SOFTWARE_FRAMEBUFFER
alignas(4) std::array<std::uint16_t, vram_pitch * vram_height> vram{};
alignas(4) std::array<std::uint16_t, vram_pitch * vram_height> framebuffer{};
#endif
int draw_packets[draw_packet_words];
ObjectPalette<32> bossRedPalette{};
ObjectPalette<256> animatedObjectPalette{};

int quarter_sine(int origin, unsigned int index) {
    const unsigned int slot = static_cast<unsigned int>(origin) + index;
    if (slot >= sizeof(gTrigTable) / sizeof(gTrigTable[0])) {
        std::fprintf(stderr, "Invalid GEX sine table index %u\n", slot);
        std::abort();
    }
    return gTrigTable[slot];
}

} // namespace gex

int tile_packet_link(const void *packet) {
    const auto base = reinterpret_cast<std::uintptr_t>(gex::draw_packets);
    const auto address = reinterpret_cast<std::uintptr_t>(packet);
    if (address < base || address - base >= sizeof(gex::draw_packets) || (address - base) % sizeof(int) != 0) {
        std::fputs("GEX tile link points outside the draw arena or is misaligned\n", stderr);
        std::abort();
    }
    return static_cast<int>((address - base) / sizeof(int));
}

int *tile_packet_at(int link, unsigned words) {
    static_assert(gex::draw_packet_words < 0xffffff, "tile links must not overlap the list terminator");
    if ((link & 0xffffff) == 0xffffff)
        return nullptr;
    if (link < 0 || link >= gex::draw_packet_words || words > static_cast<unsigned>(gex::draw_packet_words - link)) {
        std::fprintf(stderr, "GEX tile link %08x is outside the draw arena\n", static_cast<unsigned>(link));
        std::abort();
    }
    return gex::draw_packets + link;
}
int *reserve_draw_words(unsigned words) {
    const auto *end = gTileDrawArenaEnd;
    auto *const begin = gTileDrawArenaStart;
    auto *packet = gTileDrawPacketCursor;
    if (!begin || !end || !packet || words > static_cast<unsigned>(end - begin)) {
        std::fprintf(stderr, "Invalid GEX draw arena reservation: %u words\n", words);
        std::abort();
    }
    if (words > static_cast<unsigned>(end - packet))
        packet = begin;
    gTileDrawPacketCursor = packet + words;
    return packet;
}

unsigned char *reserve_draw_bytes(unsigned bytes) {
    if (bytes % sizeof(int) != 0) {
        std::fprintf(stderr, "GEX draw arena reservation is not word-aligned: %u bytes\n", bytes);
        std::abort();
    }
    return reinterpret_cast<unsigned char *>(reserve_draw_words(bytes / sizeof(int)));
}

extern "C" {
#ifndef GEX_NO_SOFTWARE_FRAMEBUFFER
std::uint16_t *gPaletteDataPtr = gex::vram.data();
std::uint16_t *gFramebufferPtr = gex::vram.data();
#else
std::uint16_t *gPaletteDataPtr = nullptr;
std::uint16_t *gFramebufferPtr = nullptr;
#endif
int gRenderCameraOffsetX = 0;
int *gTileDrawArenaEnd;
int *gTileDrawArenaStart;
int *gTileDrawPacketCursor;
int gGraphicsRenderMode, gGraphicsViewportWidth = 320, gGraphicsTilePixelSize = 8, gGraphicsViewportHeight = 232;
int gGraphicsFramebufferWidth = 320, gGraphicsFramebufferHeight = 224;

namespace {
bool gInLevelRenderFrame = false;
int gPrevRenderCamXPx = 0;

int clamp_viewport_width(int width) {
    if (width < 320)
        return 320;
    if (width > gex::vram_pitch)
        return gex::vram_pitch;
    return width & ~1;
}
} // namespace

int gex_renderer_configured_width(int windowWidth, int windowHeight) {
    if (const char *widthEnv = std::getenv("GEX_WIDTH"); widthEnv && *widthEnv) {
        const int parsed = std::atoi(widthEnv);
        if (parsed > 0)
            return clamp_viewport_width(parsed);
    }
    if (const char *aspectEnv = std::getenv("GEX_ASPECT"); aspectEnv && *aspectEnv) {
        if (std::strcmp(aspectEnv, "4:3") == 0)
            return 320;
        if (std::strcmp(aspectEnv, "16:9") == 0)
            return 398;
        if (std::strcmp(aspectEnv, "16:10") == 0)
            return 360;
        if (std::strcmp(aspectEnv, "21:9") == 0)
            return 524;
        if (std::strcmp(aspectEnv, "auto") != 0) {
            double num = 0.0, den = 0.0;
            if (std::sscanf(aspectEnv, "%lf:%lf", &num, &den) == 2 && num > 0.0 && den > 0.0)
                return clamp_viewport_width(static_cast<int>(::lround(224.0 * num / den)));
            const double ratio = std::atof(aspectEnv);
            if (ratio > 0.5)
                return clamp_viewport_width(static_cast<int>(::lround(224.0 * ratio)));
        }
    }
    if (const GexSettings *settings = gex_settings_get()) {
        if (settings->aspect_ratio == GEX_ASPECT_ORIGINAL)
            return 320;
        if (settings->aspect_ratio == GEX_ASPECT_16_9)
            return 398;
    }
    if (windowWidth > 0 && windowHeight > 0)
        return clamp_viewport_width(
            static_cast<int>(::lround(224.0 * static_cast<double>(windowWidth) / windowHeight)));
    return 320;
}

void gex_renderer_set_viewport_width(int width) {
    const int clamped = clamp_viewport_width(width);
#ifndef GEX_NO_SOFTWARE_FRAMEBUFFER
    const bool wasWide = gGraphicsFramebufferWidth > 320;
    const bool isWide = clamped > 320;
    if (wasWide != isWide) {
        auto *src = wasWide ? gex::framebuffer.data() : gex::vram.data();
        auto *dst = isWide ? gex::framebuffer.data() : gex::vram.data();
        const int copyWidth = clamped < gGraphicsFramebufferWidth ? clamped : gGraphicsFramebufferWidth;
        for (int row = 0; row < 240; ++row) {
            std::memcpy(dst + row * gex::vram_pitch, src + row * gex::vram_pitch,
                        static_cast<size_t>(copyWidth) * sizeof(std::uint16_t));
            if (clamped > copyWidth)
                std::memset(dst + row * gex::vram_pitch + copyWidth, 0,
                            static_cast<size_t>(clamped - copyWidth) * sizeof(std::uint16_t));
        }
    }
    gGraphicsFramebufferWidth = clamped;
    gFramebufferPtr = isWide ? gex::framebuffer.data() : gPaletteDataPtr;
#else
    gGraphicsFramebufferWidth = clamped;
    gFramebufferPtr = gPaletteDataPtr;
#endif
    if (!gInLevelRenderFrame) {
        const int margin = (clamped - 320) / 2;
        gGraphicsRenderMode = 0;
        gGraphicsViewportWidth = clamped;
        gRenderCameraOffsetX = margin;
    }
}

extern int gCurrentLevelIndex;
extern int gLevelLoadedLevelIndex;
extern int gLevelM1ExitLevelStateFlag;

void gex_renderer_begin_level_frame(int mapWidthFixed, int camXFixed, int minCamXFixed, int maxCamXFixed) {
    const bool firstFrame = !gInLevelRenderFrame;
    gInLevelRenderFrame = true;
    const int renderWidth = gGraphicsFramebufferWidth;
    if (renderWidth <= 320) {
        gGraphicsRenderMode = 0;
        gGraphicsViewportWidth = 320;
        gRenderCameraOffsetX = 0;
        gPrevRenderCamXPx = camXFixed >> 16;
        return;
    }
    const int mapWidthPx = mapWidthFixed >> 16;
    const int camXPx = camXFixed >> 16;
    int minXPx = minCamXFixed >> 16;
    int maxXPx = maxCamXFixed >> 16;
    if (minXPx < 0)
        minXPx = 0;
    if (maxXPx > mapWidthPx)
        maxXPx = mapWidthPx;
    if (maxXPx < minXPx) {
        minXPx = 0;
        maxXPx = mapWidthPx;
    }
    const int spanWidthPx = maxXPx - minXPx;
    int renderCamXPx = camXPx;
    // Use the currently loaded level index while a level is loaded so selecting a
    // destination on a world map (which updates gCurrentLevelIndex immediately) does
    // not switch layout mid-exit animation.
    const int activeLevelIndex =
        (gLevelLoadedLevelIndex >= 0 && gLevelLoadedLevelIndex < 1000) ? gLevelLoadedLevelIndex : gCurrentLevelIndex;
    // Title (63), Results (68), pre-level transition loading cards, and static-backed
    // overworld transitions fill the full widescreen width with tiled static while
    // centering sprites/text/HUD.
    const bool isWidescreenStaticScreen = gLevelM1ExitLevelStateFlag != 0 || activeLevelIndex == 63 ||
                                          activeLevelIndex == 68 ||
                                          (activeLevelIndex == 55 && gGraphicsBackgroundPacketsReady != 0);
    // World maps / overworld hub (49..55) and other menu screens (64..69) stay
    // centered 4:3 even when their backing tilemap is wider than 320px.
    const bool isMapScreen = activeLevelIndex >= 49 && activeLevelIndex <= 55;
    const bool isMenuScreen = activeLevelIndex >= 63 && activeLevelIndex <= 69;
    if (isWidescreenStaticScreen) {
        const int margin = (renderWidth - 320) / 2;
        gGraphicsRenderMode = 0;
        gGraphicsViewportWidth = renderWidth;
        gRenderCameraOffsetX = margin;
    } else if (mapWidthPx <= 320 || isMapScreen || isMenuScreen) {
        const int margin = (renderWidth - 320) / 2;
        gGraphicsRenderMode = margin;
        gGraphicsViewportWidth = margin + 320;
        gRenderCameraOffsetX = margin;
    } else if (spanWidthPx < renderWidth) {
        const int clampedSpan = spanWidthPx > 0 ? spanWidthPx : 320;
        const int margin = (renderWidth - clampedSpan) / 2;
        renderCamXPx = minXPx;
        gGraphicsRenderMode = margin;
        gGraphicsViewportWidth = margin + clampedSpan;
        gRenderCameraOffsetX = margin + (camXPx - renderCamXPx);
    } else {
        const int leftShift = (renderWidth - 320) / 2;
        renderCamXPx = camXPx - leftShift;
        if (renderCamXPx < minXPx)
            renderCamXPx = minXPx;
        if (renderCamXPx > maxXPx - renderWidth)
            renderCamXPx = maxXPx - renderWidth;
        gGraphicsRenderMode = 0;
        gGraphicsViewportWidth = renderWidth;
        gRenderCameraOffsetX = camXPx - renderCamXPx;
    }
    if (!firstFrame)
        gCameraPreviousFrameXPosition = static_cast<short>((renderCamXPx - gPrevRenderCamXPx) / 2);
    gPrevRenderCamXPx = renderCamXPx;
}

void gex_renderer_end_level_frame(void) {
    gInLevelRenderFrame = false;
    const int renderWidth = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
    const int margin = (renderWidth - 320) / 2;
    gGraphicsRenderMode = 0;
    gGraphicsViewportWidth = renderWidth;
    gRenderCameraOffsetX = margin;
}
int gGraphicsGfxStateFlag;
int gGraphicsRedrawRequested;
int gGraphicsGraphicsFrameViewportInitializationStateFlag;
unsigned int gGraphicsActiveBufferIndex;
int gGraphicsTilesPointer, gGraphicsTilesStateFlagSlot2;
int gGraphicsTilesPointerSlot2, gGraphicsTilesStateValue, gGraphicsTilesTableSlot6, gGraphicsTilesStateValueSlot2,
    gGraphicsTilesTableSlot7, gGraphicsTilesPointerSlot3;
int gTileSourceX, gTileSourceY, gTileDestinationX, gTileDestinationY, gTileDrawHeight, gTileDrawWidth;
int gGraphicsTilesPointerSlot4, gGraphicsTilesStateValueSlot3, gGraphicsTilesPointerSlot5;
int gTileDrawColorRed, gTileDrawColorMode, gTileDrawColorGreen, gTileDrawColorBlue;
int gPlayerPaletteConversionFrame;
unsigned short gRezColours[4][4] = {
    {0x0421, 0x1084, 0x2108, 0x39ce},
    {0x18c6, 0x2529, 0x35ad, 0x5294},
    {0x2108, 0x39ce, 0x5ad6, 0x77bd},
    {0x4631, 0x5ad6, 0x6318, 0x7fff},
};
unsigned char gTileDrawMode, gTileDrawModeFlags;
extern const int gQuadCarry8And16[]{0x800, 0}, gQuadCarry4[]{0x1000, 0};
unsigned short *gGraphicsTilesTableSlot4;
unsigned short *volatile gTilePixelBufferPointer;
unsigned char *gTileSourcePalette;
int gTileRendererUnknownMode = -1;
unsigned int gTilePixelBlueCache, gTilePixelGreenCache, gTilePixelRedCache;
unsigned short gPendingTileDrawEntries[512];
unsigned char gTileColorQuantizationTable[1024];
unsigned char gPaletteFadeInitialRed = 128, gPaletteFadeInitialGreen = 128, gPaletteFadeInitialBlue = 128;
unsigned int gGraphicsGraphicsResolveSpriteModulationColorStateFlag;
int gObjectPalWaitFadeStateFlag;
int gPaletteFadeCurrentBlue, gPaletteFadeCurrentGreen, gPaletteFadeCurrentRed;
int gFadeStepBlueFixed, gFadeStepRedFixed, gFadeStepGreenFixed;
int gFadeTargetBlueFixed, gFadeTargetGreenFixed, gFadeTargetRedFixed;
unsigned int gGraphicsColorModulationTable[32] = {
    0x080808, 0x404040, 0x202020, 0x101010, 0x101010, 0x808080, 0x404040, 0x202020, 0x181818, 0xc0c0c0, 0x606060,
    0x303030, 0x202020, 0xffffff, 0x808080, 0x404040, 0x282828, 0xffffff, 0xa0a0a0, 0x505050, 0x303030, 0xffffff,
    0xc0c0c0, 0x606060, 0x383838, 0xffffff, 0xe0e0e0, 0x707070, 0x404040, 0xffffff, 0xffffff, 0x808080,
};
int *gDraw4Data, *gDrawunk4Data;
int gDraw4Ptr, gDrawunk4Ptr;
int *gGraphicsGraphicsQueueSpriteDrawPacketsTable;
int *gGraphicsGraphicsPrepareBackgroundPacketsPointer;
unsigned short gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag;
signed char gCelDrawBufferIndex;
int gCelDrawBuffers[2];
int *gGraphicsCelDrawBufferPointer;
unsigned char gGraphicsFrameRedrawPending, gGraphicsCurrentCelBufferIndex, gCelDrawPreviousBufferIndex;
volatile unsigned gGraphicsFlushSuppressed, gGraphicsFlushCount;

void draw_tiles_inner_one(void *);
void draw_tiles_inner_two(void *);
void draw_tiles_inner_three(void *);
void draw_tiles_inner_four(void *);
void draw_tiles_inner_five(void *);
void draw_tiles_inner_six(void *);
using TileDraw = void (*)(void *);
TileDraw gGraphicsOpaqueTileDrawHandlers[4]{draw_tiles_inner_one, draw_tiles_inner_two, draw_tiles_inner_three,
                                            nullptr};
TileDraw gGraphicsTransparentTileDrawHandlers[4]{draw_tiles_inner_four, draw_tiles_inner_five, draw_tiles_inner_six,
                                                 nullptr};

alignas(4) unsigned char gGraphicsDisplayViewports[2][0x14], gGraphicsDrawEnvironments[2][0x5c];
void *gCurrentPaletteData;
char gGraphicsInitialized;
char kStrGraphicsRuntimeGFXInit[] = "GFX_Init()\n";
extern const char kStrGraphicsRuntimeGFXOpenGraphics[] = "GFX_OpenGraphics\n";
char kStrGraphicsRuntimeGFXCloseGraphics[] = "GFX_CloseGraphics\n";
char kStrGraphicsRuntimePALWaitForFade[] = "PAL_WaitForFade\n";

CachePos gImageCacheCursor;
short gImageCacheColumnMaxWidth;
DrawCacheEntry gGraphicsImageCacheRecordChainPointer, gGraphicsDrawCacheClearTableSlot5, gGraphicsDrawCacheClearTable;
DrawCacheEntry gGraphicsDrawCacheClearTableSlot4[image_cache_slot_count];
DrawCacheEntry gGraphicsDrawCacheClearTableSlot2[palette_cache_8bpp_slot_count],
    gGraphicsDrawCacheClearTableSlot3[palette_cache_4bpp_slot_count];
ImageCacheEntry rm_texture_cache_entries[terrain_texture_count], gob_texture_cache_cursor[object_texture_count];
ImageCacheEntry *gGraphicsRmTextureCacheEntries;
ImageCacheEntry *gGobTextureCacheEntries;
int rm_texture_cache_slot_count, gob_texture_cache_slot_count;
int gGameOverTvStaticDrawTiles[10][3];
int gGraphicsGameOverStaticVerticalScale = 0x400, gGraphicsGameOverVerticalCloseRate = 4;
int gGraphicsGameOverStaticHorizontalScale = 0x400, gGraphicsGameOverHorizontalCloseRate = 4,
    gGraphicsGameOverSpriteRotationStep = 0x10000;
int gGraphicsGameOverTransitionMode = 1, gGraphicsGameOverTransitionCountdown = 0x40001,
    gGraphicsGameOverTransitionFlags = 0x50000000, gGraphicsGameOverTransitionStep = 0x1000;

char kStrGraphicsRuntimeDRAWCacheInit[] = "DRAW_CacheInit()\n";
char kStrGraphicsRuntimeDRAWCacheClear[] = "DRAW_CacheClear()\n";
extern const char kStrGraphicsRuntimeInvalid8BppClutCache[] = "ERROR: invalid 8bpp clut cache slot number %d\n";
extern const char kStrGraphicsRuntimeInvalidClutCacheSlotNumber[] = "ERROR: invalid clut cache slot number %d\n";
char kStrGraphicsRuntimeReservingSlot[] = "Reserving slot %d,%d\n";
extern const char kStrGraphicsRuntimeEmptyImageP[] = "ERROR: empty image %p\n";
extern const char kStrGraphicsRuntimeInvalidCacheSlotNumber[] = "ERROR: invalid cache slot number %d\n";
char kStrGraphicsRuntimeLoadedTileTextureDataTransferring[] = "Loaded Tile Texture data... Transferring...\n";
char kStrGraphicsRuntimeResolvingTl[] = "Resolving tl %x to";
char kStrGraphicsRuntimeP[] = " %p\n";
char kStrGraphicsRuntimeResolvingTileImage[] = "Resolving tile image %x to";
char kStrGraphicsRuntimeTransferringCellP[] = "Transferring cell %p to %d,%d\n";
char kStrGraphicsRuntimeAllTextureDataTransferredCells[] = "All texture data transferred. %d cells.\n";
char kStrGraphicsRuntimeAfterRMLoadTexturesFreeblocks[] = "After RM_LoadTextures, freeblocks = %ld\n";
char kStrGraphicsRuntimeLoadedObjectTextureDataTransferring[] = "Loaded Object Texture data... Transferring...\n";
char kStrGraphicsRuntimeTransferringObjectCellPTd[] = "Transferring object cell %p (%td) to %d,%d\n";
char kStrGraphicsRuntimeWH[] = "\tw = %d, h = %d\n";
char kStrGraphicsRuntimeAllTextureDataTransferredObject[] = "All texture data transferred. %d object cells.\n";
char kStrGraphicsRuntimeAfterGOBLoadTexturesFreeblocks[] = "After GOB_LoadTextures, freeblocks = %ld\n";
char kStrGraphicsRuntimeRMExtraResolvePTile[] = "RM_ExtraResolve on %p, (tile %d)\n";
char kStrGraphicsRuntimeTileAlreadyLoadedPositionCache[] = "Tile already loaded at position %d, with cache_slot %d\n";
char kStrGraphicsRuntimeGOBExtraResolveP[] = "GOB_ExtraResolve on %p\n";
char kStrGraphicsRuntimeSettingUpOtPrefixP[] = "Setting up ot %d prefix %p, header %p, offset %x\n";
char kStrGraphicsRuntimePosition[] = "At position %d,%d\n";
}
