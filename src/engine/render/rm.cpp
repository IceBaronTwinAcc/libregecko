#include "gex/engine/render_api.h"
#include "gex/game/level_blocks.h"
#include "gex/platform/renderer.h"

void reset_direct_terrain();
void submit_direct_terrain(bool high_priority);

// --- rm_draw_tiles ---
extern "C" {
int abs(int);

extern int gDraw4Ptr;
extern int gDrawunk4Ptr;
struct Tag {
    unsigned addr : 24;
    unsigned len : 8;
};
void draw_tiles_inner(const unsigned char *, const gex::LevelState *, int, int);
void RM_DrawTiles(const gex::LevelState *level, int camX, int camY) {
    int cameraOffsetX, cameraOffsetY, rows, cols, x, n;
    const unsigned char *p;
    const int width = gex::archive_word(level->map + 0xc);
    const int height = gex::archive_word(level->map + 0x10);
    const int viewportLeft = gGraphicsRenderMode;
    const int viewportRight = gGraphicsViewportWidth > viewportLeft ? gGraphicsViewportWidth : 320;
    const int visibleWidth = viewportRight - viewportLeft;
    camX -= (gRenderCameraOffsetX - viewportLeft) << 16;
    if (camX < 0)
        camX = 0;
    cameraOffsetX = abs(gCameraPreviousFrameXPosition) << 17;
    cameraOffsetY = abs(gGraphicsTilesStateFlagSlot3) << 17;
    if (cameraOffsetY > camY)
        cameraOffsetY = camY;
    if (cameraOffsetX > camX)
        cameraOffsetX = camX;
    gDraw4Data = &gDraw4Ptr;
    gDrawunk4Data = &gDrawunk4Ptr;
    gDrawunk4Ptr = 0xffffff;
    gDraw4Ptr = 0xffffff;
    if (gex_renderer_uses_direct_submission())
        reset_direct_terrain();
    ((struct Tag *)gDrawunk4Data)->len = 0;
    p = gex::terrain_grid_slot(*level, camX - cameraOffsetX, camY - cameraOffsetY);
    rows = (height - (camY >> 24) != 1) + 1;
    cols = width - ((camX - cameraOffsetX) >> 24);
    const int maxCols = ((visibleWidth + 255) >> 8) + 2;
    if (cols > maxCols)
        cols = maxCols;
    camX = (viewportLeft << 16) - (camX & 0xff0000);
    camY = -(camY & 0xff0000);
    if (cameraOffsetX + camX > (viewportLeft << 16))
        camX -= 0x1000000;
    if (cameraOffsetY + camY > 0)
        camY -= 0x1000000;
    cameraOffsetY = width - cols;
    do {
        x = camX;
        n = cols;
        do {
            if (auto *tile = gex::resolve_level_slot(*level, p))
                draw_tiles_inner(tile, level, x, camY);
            p += 4;
            x += 0x1000000;
        } while (--n);
        p += 4 * cameraOffsetY;
        camY += 0x1000000;
    } while (--rows);
}
}

// --- rm_link_hi_pri_cels ---
extern "C" {
extern "C" {
extern int gDrawunk4Ptr;
}
extern "C" void RM_LinkHiPriCels() {
    if (gex_renderer_uses_direct_submission()) {
        submit_direct_terrain(true);
        return;
    }
    if (gDrawunk4Ptr != 0xFFFFFF) {
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = gDrawunk4Ptr;
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = gDrawunk4Data;
    }
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0xFFFF;
}
}

// --- rm_link_lo_pri_cels ---
extern "C" {
extern "C" {
extern int gDraw4Ptr;
}
extern "C" void RM_LinkLoPriCels() {
    if (gex_renderer_uses_direct_submission()) {
        submit_direct_terrain(false);
        return;
    }
    if (gDraw4Ptr != 0xFFFFFF) {
        *gGraphicsGraphicsQueueSpriteDrawPacketsTable = gDraw4Ptr;
        gGraphicsGraphicsQueueSpriteDrawPacketsTable = gDraw4Data;
    }
    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0xFFFF;
}
}
