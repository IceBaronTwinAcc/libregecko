#include "gex/engine/glob_runtime.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/sprite_image.h"
#include "gex/game/object.h"
#include "gex/platform/renderer.h"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace {
ImageCacheEntry textures[3]{};
DrawCacheEntry cached{};
GlobExtra extra{};
GlobExtra *extras[]{&extra, nullptr};
GXObFrame frame{};
std::array<gex::TexturedQuadDraw, 2> draws{};
unsigned draw_count, image_calls;

struct Renderer : gex::RendererBackend {
    bool upload_vram(Rect16, const void *, VramPixelEncoding) override {
        return true;
    }
    void submit_packet_chain(int) override {
        std::abort();
    }
    int present() override {
        return 1;
    }
    bool uses_direct_submission() const override {
        return true;
    }
    void draw_textured_quad(const gex::TexturedQuadDraw &draw) override {
        if (draw_count >= draws.size())
            std::abort();
        draws[draw_count++] = draw;
    }
};
} // namespace

extern "C" {
GXObject *gPlayerObject;
void *platform_support_object;
int gGameFrameCounter, gLevelM1PlayLevelStateFlag, gLevelM1PlayLevelStateFlagSlot3;
int gRenderCameraOffsetX, gGraphicsRenderMode, gGraphicsViewportWidth = 320;
short gCameraPreviousFrameXPosition, gGraphicsTilesStateFlagSlot3;
ImageCacheEntry *gGobTextureCacheEntries = textures;
int *gGraphicsGraphicsQueueSpriteDrawPacketsTable;
unsigned short gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag;
unsigned char *const gObject94OverlayPaletteA = nullptr, *const gObject94OverlayPaletteB = nullptr;
unsigned char gPaletteOverlayDebugMessage[32]{};
unsigned char *gCollisionEffectPalettePointers[4]{};

void graphics_operation_secondary(GXObject *);
GXObFrame *GOB_GetCurrentFrameOrReset(GXObject *) {
    return &frame;
}
void GOB_DisplayObject(GXObject *) {
    std::abort();
}
uint32_t graphics_resolve_sprite_modulation_color(uint32_t color) {
    return color;
}
DrawCacheEntry *image_clean_one(unsigned char *) {
    std::abort();
}
DrawCacheEntry *image_operation(unsigned char *) {
    ++image_calls;
    return &cached;
}
unsigned short select_tile_clean_one(void *palette, VramPixelEncoding encoding) {
    if (palette != extra.palette || encoding != VramPixelEncoding::little_endian)
        std::abort();
    return 0x1357;
}
}

int *reserve_draw_words(unsigned) {
    std::abort();
}
int tile_packet_link(const void *) {
    std::abort();
}

int main() {
    Renderer renderer;
    gex::bind_renderer(&renderer);
    unsigned char storage[45]{};
    auto *image = storage + 1;
    gex::write_archive_word(image, 8 << 16);
    gex::write_archive_word(image + 4, 6 << 16);
    gex::write_archive_word(image + 8, static_cast<uint32_t>(-65536));
    gex::write_archive_word(image + 12, static_cast<uint32_t>(-131072));
    gex::write_archive_half(image + 18, 1);
    gex::write_archive_half(image + 20, 0x100);
    image[22] = 3;
    image[23] = 2;
    gex::write_archive_half(image + 24, 1);
    gex::write_archive_half(image + 26, 2);
    gex::write_archive_half(image + 28, 0x100);
    image[30] = 4;
    image[31] = 6;
    gex::write_archive_half(image + 32, 4);
    textures[1].id = textures[2].id = 0x07040101;
    cached.clut = 0x101;
    cached.field12 = 4;
    cached.field13 = 7;
    cached.prev = &cached;
    extra.image = image;
    extra.color = 0x00123457;
    frame.extras = extras;
    GXObject object{};
    object.gob_xpos = 100 << 16;
    object.gob_ypos = 50 << 16;
    object.gob_xScale = 2 << 16;
    object.gob_yScale = 1 << 15;
    object.gob_flags2 = 0x1000000;
    bool ok = true;
    for (bool table : {false, true}) {
        image[16] = table ? 0x41 : 1;
        draw_count = image_calls = 0;
        graphics_operation_secondary(&object);
        ok &= draw_count == 2 && image_calls == (table ? 0u : 1u);
        const auto &first = draws[0];
        const auto &second = draws[1];
        ok &= first.x[0] == 100 && first.x[1] == 106 && first.y[0] == 50 && first.y[2] == 51 && second.x[0] == 106 &&
              second.x[1] == 114 && second.y[0] == 49 && second.y[2] == 52 && first.u[0] == 4 && first.u[1] == 7 &&
              first.v[0] == 7 && first.v[2] == 9 && first.tpage == 0x101 && first.clut == 0x1357 && first.red == 0x57 &&
              first.green == 0x34 && first.blue == 0x12;
    }
    gex::write_archive_half(image + 24, 0xfffd);
    gex::write_archive_half(image + 26, 0x8001);
    const auto segment = gex::read_sprite_image_segment(image + 20);
    ok &= segment.x == -3 && segment.y == -32767;
    gex::bind_renderer(nullptr);
    if (!ok)
        std::fputs("Packed transformed-sprite regression\n", stderr);
    return ok ? 0 : 1;
}
