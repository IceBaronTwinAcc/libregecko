#include "gex/engine/block_requests.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/glob_scripts.h"
#include "gex/engine/unaligned.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/engine/parallax.h"
#include "gex/engine/sprite_submit.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
short gBackgroundPaletteBlendStart, gBackgroundPaletteBlendEnd;
int gGraphicsRenderMode = 0;
int gGraphicsViewportWidth = 320;
void TracePrintf_Debug(const char *, ...) {}
}

namespace {
struct InvalidGlob {};
unsigned resolves, submissions;
void *submitted_palette;
char *submitted_image;
int16_t submitted_x, submitted_y;
uint32_t submitted_color;
VramPixelEncoding submitted_encoding;
} // namespace

void *gex_allocate(size_t size, bool zero) {
    return zero ? std::calloc(1, size) : std::malloc(size);
}
void gex_deallocate(void *data) {
    std::free(data);
}
void gex_cdio_debug(const char *text) {
    std::fputs(text, stderr);
}
void gex_debug_break() {
    throw InvalidGlob{};
}
extern "C" void assert_fail(const char *, ...) {
    throw InvalidGlob{};
}
extern "C" void gob_resolve_extra_texture_materials(unsigned char *image) {
    ++resolves;
    gex::write_archive_half(image + 18, 0);
}
extern "C" void graphics_operation_primary(char *image, int16_t x, int16_t y, void *palette, uint32_t color, uint32_t,
                                           int16_t, int16_t, VramPixelEncoding encoding) {
    ++submissions;
    submitted_image = image;
    submitted_palette = palette;
    submitted_x = x;
    submitted_y = y;
    submitted_color = color;
    submitted_encoding = encoding;
}

int main() {
    unsigned char bytes[gex::retail_block_bytes + 1]{}, second[gex::retail_block_bytes + 1]{};
    auto *asset = bytes + 1;
    auto *scripts = second + 3;
    const auto word = [&](unsigned offset, uint32_t value) { gex::write_archive_word(asset + offset, value); };
    word(0, 0x21);
    word(4, 0x61);
    word(8, 1);
    word(12, 2);
    word(16, 0x71);
    word(0x20, 0x41);
    word(0x24, 0x51);
    word(0x40, 0x81);
    word(0x50, 0x81);
    word(0x60, 0x100003);
    word(0x70, 1);
    word(0x74, 1);
    word(0x80, 3);
    word(0x84, 0x89abcdef);
    word(0x90, 0x341);
    word(0x94, 0xb1);
    word(0x98, 0xd1);
    word(0x9c, 0x311);
    word(0xa0, 0x321);
    word(0xb0, 1);
    word(0xb4, 0xc1);
    word(0xc0, 0x301);
    word(0xc4, 0x361);
    word(0xd0, 0xe1);
    word(0xe0, 0x00010002);
    word(0xe8, 0x121);
    word(0xec, 0x221);
    word(0xf0, 0x11223344);
    word(0x120, 0x10000);
    word(0x124, 0x10000);
    asset[0x130] = 1;
    gex::write_archive_half(asset + 0x132, 0xffff);
    gex::write_archive_half(asset + 0x134, 1);
    word(0x220, 0xffff0000);
    word(0x340, 0xfff00002);
    word(0x344, 0xffe00000);
    word(0x348, 0x00100000);
    word(0x34c, 0x00200000);
    word(0x350, 0x80000000);
    word(0x300, 2);
    word(0x304, 0x00170000);
    word(0x308, 0xfff10000);
    word(0x30c, 0xfffd0000);
    word(0x310, 0x00200000);
    word(0x360, 1);
    word(0x364, 0xffe00000);
    word(0x368, 0x00010000);
    word(0x320, 0xfff00000);
    word(0x324, 0x00200000);
    word(0x328, 5);
    for (unsigned i = 0; i <= 5; ++i)
        asset[0x32c + i] = 17 + i;
    gex::write_archive_word(scripts, 4);
    unsigned char expected[gex::retail_block_bytes];
    std::memcpy(expected, asset, sizeof(expected));
    gex::write_archive_half(expected + 0x132, 0);
    auto **sectors = gex::allocate_sector_table(2);
    if (!sectors)
        return 1;
    sectors[0] = asset;
    sectors[1] = second + 1;
    auto *glob = GOB_ResolveLoadObject(sectors, 1);
    auto *frame = gex::glob_frame(glob, 0, 0);
    bool good =
        glob == gex::find_glob(asset) && glob == gex::find_glob(glob) && GOB_ResolveLoadObject(sectors, 1) == glob &&
        resolves == 1 && gex::glob_frame(glob, 1, 0) == frame && !gex::glob_frame(glob, 0, 1) &&
        frame->word4 == 0x89abcdef && gex::load_native_u32(frame->data) == 0xfff00002 &&
        gex::load_native_u32(frame->data + 4) == 0xffe00000 && gex::load_native_u32(frame->data + 8) == 0x00100000 &&
        gex::load_native_u32(frame->data + 12) == 0x00200000 && gex::load_native_u32(frame->data + 16) == 0x80000000 &&
        frame->frames->last == 1 && gex::load_native_u32(frame->frames->frames[0]) == 2 &&
        gex::load_native_u32(frame->frames->frames[0] + 4) == 0x00170000 &&
        gex::load_native_u32(frame->frames->frames[0] + 8) == 0xfff10000 &&
        gex::load_native_u32(frame->frames->frames[1]) == 1 &&
        gex::load_native_u32(frame->frames->frames[1] + 4) == 0xffe00000 && !frame->frames->frames[2] &&
        frame->hotspot_a == asset + 0x310 && gex::load_native_u32(frame->hotspot_b) == 0xfff00000 &&
        gex::load_native_u32(frame->hotspot_b + 4) == 0x00200000 && gex::load_native_u32(frame->hotspot_b + 8) == 5 &&
        frame->hotspot_b[12] == 17 && frame->hotspot_b[17] == 22 && frame->extras[0]->image == asset + 0x120 &&
        frame->extras[0]->palette == asset + 0x224 && !frame->extras[1] &&
        gex::first_glob_script_set(glob) == scripts && glob->gxlob_numFrames[0] == 1 && glob->gxlob_numFrames[1] == 1 &&
        std::memcmp(asset, expected, sizeof(expected)) == 0;
    unsigned char tile[16]{};
    gex::write_archive_word(tile + 12, 1);
    background_draw_visible_parts(tile, asset, 0x20000, 0x30000);
    good &= !gex::archive_word(tile + 12) && submissions == 1 &&
            submitted_image == reinterpret_cast<char *>(asset + 0x120) && submitted_palette == asset + 0x224 &&
            submitted_x == 3 && submitted_y == 5 && submitted_color == 0x11223344 &&
            submitted_encoding == VramPixelEncoding::little_endian;
    gex::write_archive_word(tile + 8, UINT32_MAX);
    background_draw_visible_parts(tile, asset, 0, 0);
    good &= submissions == 1;
    try {
        gex::glob_frame(glob, 2, 0);
        good = false;
    } catch (const InvalidGlob &) {
    }
    // Sharing packed bytes must not merge ownership across different archives.
    for (unsigned iteration = 0; iteration < 2; ++iteration) {
        auto **other = gex::allocate_sector_table(2);
        if (!other)
            return 1;
        other[0] = asset;
        other[1] = second + 1;
        good &= gex::find_glob(asset) == glob;
        auto *copy = gex::build_glob(other, asset);
        good &= copy != glob && gex::glob_frame(copy, 0, 0) != frame &&
                gex::glob_frame(copy, 0, 0) == gex::glob_frame(copy, 1, 0) && resolves == iteration + 2;
        good &= gex::find_glob(asset) == copy && gex::find_glob(copy) == copy && gex::find_glob(glob) == glob;
        good &= gex::find_glob(asset) == copy && gex::find_glob(glob) == glob && gex::find_glob(asset) == copy;
        gex::release_sector_table(other);
        good &= gex::find_glob(asset) == glob && !gex::find_glob(copy) && gex::build_glob(sectors, asset) == glob &&
                gex::glob_frame(glob, 0, 0) == frame;
    }
    gex::release_sector_table(sectors);
    good &=
        !gex::find_glob(asset) && !gex::find_sector_table(asset) && std::memcmp(asset, expected, sizeof(expected)) == 0;
    if (!good)
        std::fputs("Native GLOB graph, rendering, immutable links or archive lifetime regression\n", stderr);
    return good ? 0 : 1;
}
