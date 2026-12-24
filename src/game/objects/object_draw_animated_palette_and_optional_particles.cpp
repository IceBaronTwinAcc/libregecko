#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/unaligned.h"
#include "gex/game/object_api.h"
extern "C" {
#include "gex/engine/glob_runtime.h"
#include "gex/engine/script_api.h"
extern const unsigned char *gAnimatedObjectPalettes[1];

int object_draw_animated_palette_and_particles(GXObject *object, int arg) {
    int i, j;
    GXObFrame *frame = GOB_GetCurrentFrameWithDefault(object);
    if (frame) {
        char *inlinePaletteStorage = reinterpret_cast<char *>(object->gob_extra118);
        object->set_plut(inlinePaletteStorage + 4);
        object->gob_yScale -= 0x100;
        if (object->gob_work2 != 0x20)
            ++object->gob_work2;
        if (!arg && !(UTL_ReallyRandom32() & 7)) {
            GXObject *added = GOB_AddObject(
                0x5c, object->gob_work4 - ((UTL_ReallyRandom32() & 0xf) << 16) + object->gob_xpos + 0x70000,
                object->gob_work5 - ((UTL_ReallyRandom32() & 0xf) << 16) + object->gob_ypos + 0x70000,
                gScriptCurrentGlob);
            if (added) {
                added->gob_flags |= 0xc000;
                added->gob_maxxVel = 0x7fff0000;
                added->gob_xVel = ((UTL_ReallyRandom32() & 0xf) << 15) - 0x38000;
                added->gob_maxyVel = 0x7fff0000;
                added->gob_yVel = -UTL_ReallyRandom(0x40000);
                added->gob_yAccl = 0x4000;
                added->gob_currentFrameGroup = 0x1b;
                added->gob_work0 = 6;
                added->gob_state = 0x30;
                if (object->gob_flags2 & 0x40)
                    added->gob_flags2 |= 0x40;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(added), reinterpret_cast<GXObject *>(object));
            }
        }
        GlobExtra **p = frame->extras;
        if (p && *p) {
            GlobExtra *node = *p;
            int count = object->gob_work2;
            const unsigned char *src = gAnimatedObjectPalettes[arg] + static_cast<int32_t>(object->gob_work1) * 2 + 4;
            if (gex::archive_half(src + count * 2) == 0xffff) {
                if (!(object->gob_flags2 & 0x20000))
                    GOB_Remove(reinterpret_cast<GXObject *>(object));
                return 1;
            }
            unsigned short *dst;
            unsigned char *base = node->palette;
            if (*reinterpret_cast<const char *>(base - 4) == 0) {
                dst = reinterpret_cast<unsigned short *>(inlinePaletteStorage + 6);
                gex::write_archive_word(reinterpret_cast<unsigned char *>(inlinePaletteStorage), 0xffffff00u);
                gex::store_native_u16(inlinePaletteStorage + 4, 0);
                int copied = 1;
                if (count > 1) {
                    copied = count;
                    for (i = 1; i < count; ++i, src += 2)
                        *dst++ = gex::archive_half(src);
                }
                src = base + copied * 2;
                for (j = copied; j < 0x10; ++j, src += 2)
                    *dst++ = gex::archive_half(src);
            } else {
                const unsigned char *animSrc = src;
                dst = gex::animatedObjectPalette.colors;
                object->set_plut(dst);
                gex::animatedObjectPalette.reset(true);
                int row = 0;
                do {
                    int copied = 0;
                    src = animSrc;
                    for (i = 0; i < count; ++i, src += 2) {
                        *dst++ = gex::archive_half(src);
                        copied = count;
                    }
                    src = base + (copied + row) * 2;
                    if (copied < 0x20)
                        for (j = copied; j < 0x20; ++j, src += 2)
                            *dst++ = gex::archive_half(src);
                    row += 0x20;
                } while (row < 0x100);
                gex::animatedObjectPalette.colors[0] = 0;
            }
            if (!(object->gob_flags2 & 0x40))
                GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
            else {
                int x = object->gob_xpos, y = object->gob_ypos, top = object->gob_xScale, bottom = object->gob_yScale;
                object_apply_depth_scale_and_draw_offset(object);
                GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
                object->gob_xpos = x;
                object->gob_ypos = y;
                object->gob_xScale = top;
                object->gob_yScale = bottom;
            }
        }
        ++object->gob_work1;
    }
    return 0;
}
}