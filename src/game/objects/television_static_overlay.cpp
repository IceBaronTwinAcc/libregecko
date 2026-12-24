#include "gex/game/gob.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/object.h"
#include "gex/engine/archive_file.h"

#include "gex/engine/globals.h"
#include "gex/engine/render_api.h"

// --- television_static_overlay_do_it_section ---
extern "C" {
extern "C" void television_static_overlay_do_it() {}
}

// --- television_static_overlay_draw_section ---
extern "C" {

void television_static_overlay_draw(GXObject *gob) {
    const unsigned char *src;
    unsigned short *dst;
    unsigned short *pal;
    void *palette;
    int i;
    unsigned short t;
    int y;
    int frame;
    auto *loadData = static_cast<Glob *>(gob->load_data());
    src = loadData->gxlob_anims[gob->gob_currentFrameGroup][0]->extras[0]->palette;
    pal = reinterpret_cast<unsigned short *>(&gob->gob_extra118[1]);
    gex::write_archive_word(reinterpret_cast<unsigned char *>(&gob->gob_extra118[0]), 0xffffff00u);
    *pal = gex::archive_half(src);
    dst = pal + 1;
    if (gob->gob_work0) {
        gob->gob_work0 = 0;
        for (i = 1; i < 16; ++i)
            pal[i] = gex::archive_half(src + i * 2);
    } else {
        for (i = 2; i; i--) {
            t = dst[10];
            dst[10] = dst[8];
            dst[8] = dst[6];
            dst[6] = dst[4];
            dst[4] = dst[2];
            dst[2] = dst[0];
            dst[0] = t;
            dst++;
        }
    }
    palette = gob->plut();
    y = gob->gob_ypos;
    gob->set_plut(pal);
    frame = gob->gob_currentFrameIndex;
    gob->gob_ypos = y - gob->gob_work1 - 0x80000;
    if (gCurrentLevelIndex == 0x86)
        gob->gob_ypos -= 0x100000;
    gob->gob_currentFrameIndex = 0;
    gob->gob_xpos = 0x9f0000;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    if (gGraphicsFramebufferWidth > 320 && gGraphicsRenderMode == 0 &&
        gGraphicsViewportWidth >= gGraphicsFramebufferWidth) {
        for (int tx = 0x9f0000 - 0x1400000; (tx >> 16) + gRenderCameraOffsetX + 161 > 0; tx -= 0x1400000) {
            gob->gob_xpos = tx;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        }
        for (int tx = 0x9f0000 + 0x1400000; (tx >> 16) + gRenderCameraOffsetX - 159 < gGraphicsFramebufferWidth;
             tx += 0x1400000) {
            gob->gob_xpos = tx;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        }
        gob->gob_xpos = 0x9f0000;
    }
    gob->gob_ypos = y;
    gob->gob_currentFrameIndex = frame;
    gob->set_plut(palette);
    if (gob->gob_work3)
        gob->gob_ypos = gob->gob_work3 + y;
    gob->gob_work1 += 0x70000;
    gob->gob_work1 &= 0x3f0000;
}
}

// --- television_static_overlay_init_section ---
extern "C" {
extern "C" void television_static_overlay_init(GXObject *gob) {
    gob->gob_work0 = 1;
    gob->gob_work1 = 0;
    gob->gob_flags2 |= 0x1000000;
}
}
