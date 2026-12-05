#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include <cstring>
// --- pause_capture_backdrop ---
extern "C" short gMenuPauseControlKeys[];
extern "C" void pause_capture_backdrop(void) {
    const int width = gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320;
    auto *sourceRow = gFramebufferPtr;
    auto *backdropRow = gFramebufferPtr + 240 * 1024;
    for (int row = 0xf0; row; --row) {
        std::memcpy(backdropRow, sourceRow, static_cast<size_t>(width) * sizeof(*sourceRow));
        sourceRow += 1024;
        backdropRow += 1024;
    }
    // Dim each RGB channel independently so shifting cannot bleed across channel boundaries.
    auto *pixels = gFramebufferPtr + 240 * 1024;
    for (int dimRow = 0xf0; dimRow; --dimRow) {
        for (int column = 0; column < width; ++column)
            pixels[column] = (pixels[column] & 0x7bde) >> 1;
        pixels += 1024;
    }
    // Keep the dimmed image visible through the pause overlay's color-keyed pixels.
    short key = gMenuPauseControlKeys[0];
    short *palette = gMenuPauseControlKeys;
    const int overlayX = (width - 0x8a) / 2;
    auto *overlay = reinterpret_cast<short *>(gFramebufferPtr + 346 * 1024 + overlayX);
    for (int overlayRow = 0x1b; overlayRow; --overlayRow) {
        for (int overlayColumn = 0; overlayColumn < 0x8a; ++overlayColumn) {
            short value = *palette++;
            if (key != value)
                overlay[overlayColumn] = value;
        }
        overlay += 1024;
    }
}

// --- pause_effect_seed_motion_at_screen_edge ---
extern "C" {

void pause_effect_seed_motion_at_screen_edge(void) {
    unsigned int randomValue;
    int randomCoordinate;

    randomValue = UTL_ReallyRandom32();
    switch (randomValue & 3) {
    case 0:
        gGamePauseEffectX = 0;
        randomCoordinate = UTL_ReallyRandom(0xf0);
        gGamePauseEffectY = randomCoordinate << 16;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate + 0x10) * 0x10000;
        break;
    case 1:
        gGamePauseEffectX = 0x13f0000;
        randomCoordinate = UTL_ReallyRandom(0xf0);
        gGamePauseEffectY = randomCoordinate << 16;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate + 0x90) * 0x10000;
        break;
    case 2:
        randomCoordinate = UTL_ReallyRandom(0x140);
        gGamePauseEffectX = randomCoordinate << 16;
        gGamePauseEffectY = 0;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate - 0x30) * 0x10000;
        break;
    case 3:
        randomCoordinate = UTL_ReallyRandom(0x140);
        gGamePauseEffectX = randomCoordinate << 16;
        gGamePauseEffectY = 0xef0000;
        randomCoordinate = UTL_ReallyRandom(0x60);
        gGamePauseEffectAngle = (randomCoordinate + 0x50) * 0x10000;
        break;
    }

    gGamePauseEffectSpawnTimer = 0;
    gGamePauseEffectAngle &= 0xff0000;
}

void GEX_AfterTarget(void) {}
}
