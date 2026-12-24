#include "gex/engine/glob_runtime.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/unaligned.h"
#include "gex/game/object.h"

#include <cstdlib>

namespace {
GlobExtra extra{};
GlobExtra *extras[]{&extra, nullptr};
GXObFrame frame{};
unsigned draws, removals;
} // namespace

namespace gex {
ObjectPalette<256> animatedObjectPalette{};
}

extern "C" {
const unsigned char *gAnimatedObjectPalettes[1];
void *gScriptCurrentGlob;
int object_draw_animated_palette_and_particles(GXObject *, int);
GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *) {
    return &frame;
}
unsigned int UTL_ReallyRandom32() {
    return 1;
}
int UTL_ReallyRandom(int) {
    std::abort();
}
GXObject *GOB_AddObject(int, int, int, void *) {
    std::abort();
}
void GOB_PutObjectInfrontOfObject(GXObject *, GXObject *) {
    std::abort();
}
void GOB_Remove(GXObject *) {
    ++removals;
}
void GOB_DisplayObjectScaleAndRotate(GXObject *) {
    ++draws;
}
void object_apply_depth_scale_and_draw_offset(GXObject *) {
    std::abort();
}
}

bool test_animated_palette() {
    unsigned char base_storage[517]{}, animated_storage[80]{};
    auto *base = base_storage + 5;
    auto *animated = animated_storage + 1;
    for (unsigned i = 0; i < 256; ++i)
        gex::write_archive_half(base + i * 2, static_cast<uint16_t>(0x8100 + i));
    for (unsigned i = 0; i < 32; ++i)
        gex::write_archive_half(animated + 4 + i * 2, static_cast<uint16_t>(0x1200 + i));
    frame.extras = extras;
    extra.palette = base;
    gAnimatedObjectPalettes[0] = animated;
    bool ok = true;
    for (bool large : {false, true}) {
        GXObject object{};
        object.gob_work1 = 1;
        object.gob_work2 = 2;
        object.gob_yScale = 0x10000;
        gex::write_archive_word(base - 4, large ? 1 : 0);
        draws = removals = 0;
        ok &= object_draw_animated_palette_and_particles(&object, 0) == 0 && draws == 1 && removals == 0 &&
              object.gob_work1 == 2;
        const auto *colors = static_cast<const unsigned char *>(object.plut());
        ok &= gex::archive_word(colors - 4) == (large ? 0xffffff01u : 0xffffff00u);
        if (large) {
            for (unsigned row = 0; row < 256; row += 32) {
                for (unsigned col = 0; col < 32; ++col) {
                    const auto expected = row + col == 0 ? 0 : col < 3 ? 0x1201 + col : 0x8100 + row + col;
                    ok &= gex::load_native_u16(colors + (row + col) * 2) == expected;
                }
            }
        } else {
            ok &= gex::load_native_u16(colors) == 0 && gex::load_native_u16(colors + 2) == 0x1201 &&
                  gex::load_native_u16(colors + 4) == 0x1202;
            for (unsigned i = 3; i < 16; ++i)
                ok &= gex::load_native_u16(colors + i * 2) == 0x8100 + i;
        }
    }
    GXObject ended{};
    ended.gob_work1 = 1;
    ended.gob_work2 = 2;
    gex::write_archive_half(animated + 12, 0xffff);
    draws = removals = 0;
    ok &= object_draw_animated_palette_and_particles(&ended, 0) == 1 && draws == 0 && removals == 1;
    return ok;
}
