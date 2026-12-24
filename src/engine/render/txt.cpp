#include "gex/engine/globals.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_records.h"
#include "gex/game/object.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/font.h"
#include "gex/platform/renderer.h"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include "gex/game/globals.h"

// --- txt_draw_print ---

static_assert(sizeof(DR_MODE) == 12 && sizeof(SPRT) == 20, "fixed software draw packet layout");

using Glyph = GexGlyph;
using Font = GexFont;
extern "C" {

extern int gGraphicsTxtCounter;
extern int gGraphicsTxtStateFlagSlot2;

int abs(int);
void tiles_set_packet_vram_offset(DR_MODE *p, int tileRow, int baseOffset, unsigned int tileColumn);
void TXT_DrawPrint(char *text, int) {
    Font *font = static_cast<Font *>(gGraphicsTxtStateFlag);
    unsigned short paletteSlot;
    DR_MODE *drawModePacket;
    [[maybe_unused]] DR_MODE *src;
    SPRT *spritePacket;
    [[maybe_unused]] SPRT *ssrc;
    Glyph *glyph;
    GXObject *trackedObject;
    short objectOffsetX;
    short objectOffsetY;
    int characterCode;
    int positionDelta;
    const bool direct = gex_renderer_uses_direct_submission();
    if (!direct)
        drawModePacket = reinterpret_cast<DR_MODE *>(reserve_draw_bytes(0x18));
    paletteSlot = select_tile_clean_one(font->graphics, VramPixelEncoding::little_endian);
    if (!direct) {
        tiles_set_packet_vram_offset(drawModePacket, 0, 1, gFontAtlasTexturePage);
        gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = gFontAtlasTexturePage;
        drawModePacket++;
        *drawModePacket = drawModePacket[-1];
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(drawModePacket);
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = (int *)drawModePacket;
    }
    trackedObject = reinterpret_cast<GXObject *>(gObjectFloatingScoreTextMotionAnchor);
    if (trackedObject && trackedObject->gob_lastDrawFrame - gGameFrameCounter == -1) {
        positionDelta = trackedObject->gob_xpos - trackedObject->gob_lastDrawX;
        if (positionDelta < 0)
            positionDelta += 0x10000;
        objectOffsetX = (positionDelta >> 17) - gCameraPreviousFrameXPosition;
        positionDelta = reinterpret_cast<GXObject *>(gObjectFloatingScoreTextMotionAnchor)->gob_ypos -
                        reinterpret_cast<GXObject *>(gObjectFloatingScoreTextMotionAnchor)->gob_lastDrawY;
        if (positionDelta < 0)
            positionDelta += 0x10000;
        objectOffsetY = (positionDelta >> 17) - gGraphicsTilesStateFlagSlot3;
        if (abs(objectOffsetY) + abs(objectOffsetX) > 100) {
            objectOffsetX = 0;
            objectOffsetY = 0;
        }
    } else {
        objectOffsetY = 0;
        objectOffsetX = 0;
    }
    while (*text) {
        characterCode = *text++;
        if (characterCode >= 'a' && characterCode <= 'z')
            characterCode -= 0x20;
        if ((unsigned)characterCode >= font->first && (unsigned)characterCode <= font->last) {
            auto decoded_glyph = gex_font_glyph(*font, characterCode - font->first);
            glyph = &decoded_glyph;
            const int screenOffsetX = gGraphicsFramebufferWidth > 320 ? (gGraphicsFramebufferWidth - 320) / 2 : 0;
            if (direct) {
                const gex::SpriteDraw draw{static_cast<int16_t>(gGraphicsTxtCounter + screenOffsetX - objectOffsetX),
                                           static_cast<int16_t>(gGraphicsTxtStateFlagSlot2 - objectOffsetY),
                                           glyph->w,
                                           glyph->h,
                                           static_cast<uint8_t>(glyph->u + gFontAtlasUOffset),
                                           static_cast<uint8_t>(glyph->v + gFontAtlasVOffset),
                                           static_cast<uint16_t>(gFontAtlasTexturePage),
                                           paletteSlot,
                                           gPaletteFadeInitialBlue,
                                           gPaletteFadeInitialGreen,
                                           gPaletteFadeInitialRed,
                                           static_cast<uint8_t>((gFontAtlasTexturePage >> 5) & 3),
                                           false,
                                           true};
                gex_renderer_draw_sprite(&draw);
                gGraphicsTxtCounter += font->spacing + glyph->w;
                continue;
            }
            spritePacket = reinterpret_cast<SPRT *>(reserve_draw_bytes(0x28));
            spritePacket->code = 0x64;
            spritePacket->x0 = gGraphicsTxtCounter + screenOffsetX;
            spritePacket->y0 = gGraphicsTxtStateFlagSlot2;
            spritePacket->w = glyph->w;
            spritePacket->h = glyph->h;
            spritePacket->r0 = gPaletteFadeInitialBlue;
            spritePacket->g0 = gPaletteFadeInitialGreen;
            spritePacket->b0 = gPaletteFadeInitialRed;
            spritePacket->u0 = glyph->u + gFontAtlasUOffset;
            spritePacket->v0 = glyph->v + gFontAtlasVOffset;
            spritePacket->paletteSlot = paletteSlot;
            spritePacket++;
            *spritePacket = spritePacket[-1];
            spritePacket->x0 -= objectOffsetX;
            spritePacket->y0 -= objectOffsetY;
            *gGraphicsGraphicsQueueSpriteDrawPacketsTable = tile_packet_link(spritePacket);
            gGraphicsGraphicsQueueSpriteDrawPacketsTable = (int *)spritePacket;
            gGraphicsTxtCounter += font->spacing + glyph->w;
        }
    }
}
}

// --- txt_draw_print_fp ---
extern "C" void TXT_DrawPrintFP(int xPos, int yPos, const char *text, ...) {
    char formattedText[0x64];
    std::va_list formatArgs;
    va_start(formatArgs, text);
    const int size = std::vsnprintf(formattedText, sizeof(formattedText), text, formatArgs);
    va_end(formatArgs);
    if (size < 0 || size >= static_cast<int>(sizeof(formattedText))) {
        std::fputs("GEX HUD text formatting failed or exceeded its buffer\n", stderr);
        std::abort();
    }
    TXT_DrawPrintP(xPos, yPos, formattedText, 0);
}

// --- txt_draw_print_p ---
extern "C" {
extern int gGraphicsTxtCounter;
extern int gGraphicsTxtStateFlagSlot2;
}

extern "C" void TXT_DrawPrintP(int xpos, int ypos, char *text, int a4) {
    gGraphicsTxtCounter = xpos >> 16;
    gGraphicsTxtStateFlagSlot2 = ypos >> 16;
    TXT_DrawPrint(text, a4);
}

// --- txt_unload_font ---
extern "C" {

extern "C" void TXT_UnloadFont(void *loadedLevel) {
    free_memory(static_cast<GexFont *>(loadedLevel)->data);
}
}
