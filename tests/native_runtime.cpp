#include "gex/engine/block_requests.h"
#include "gex/game/encounter_scripts.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/platform/renderer.h"
#include "gex/engine/parallax.h"
#include "gex/engine/script_returns.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object_storage.h"

#include <cstdio>
#include <cstdlib>
#include <cstdint>

#ifdef GEX_NATIVE_RUNTIME_PROBE
void *gex_allocate(size_t size, bool zero) {
    return zero ? std::calloc(1, size) : std::malloc(size);
}
void gex_deallocate(void *memory) {
    std::free(memory);
}
void gex_cdio_debug(const char *text) {
    std::fputs(text, stderr);
}
extern "C" [[noreturn]] void SCRIPT_ExitScriptError(char *text) {
    std::fputs(text, stderr);
    std::abort();
}
#endif

extern "C" {
short gBackgroundPaletteBlendStart, gBackgroundPaletteBlendEnd;
int gGraphicsRenderMode = 0;
int gGraphicsViewportWidth = 320;
int gRenderCameraOffsetX = 0;
void gex_renderer_reset_vram() {}
}

bool test_glob_extras();
bool test_native_texture_loaders();
bool test_native_cache_release();
bool test_native_cache_owners();
bool test_native_unpack();
bool test_native_blocks();
bool test_native_motion_paths();

namespace {
unsigned draws;
const unsigned char *drawn_glob;
} // namespace

extern "C" void background_draw_visible_parts(unsigned char *, const unsigned char *glob, int, int) {
    ++draws;
    drawn_glob = glob;
}

int main() {
    auto **empty = gex::allocate_sector_table(0);
    if (!empty)
        return 1;
    bool ok = !empty[0] && !gex::allocate_sector_table(-1);
    gex::release_sector_table(empty);
    alignas(void *) unsigned char storage[gex::retail_block_bytes + 1]{};
    auto *asset = storage + 1;
    auto **sectors = gex::allocate_sector_table(1);
    if (!sectors)
        return 1;
    sectors[0] = asset;
    auto *layer = asset + 0x200;
    auto *tile = asset + 0x300;
    auto *glob = asset + 0x400;
    const auto put = [](unsigned char *record, unsigned index, uint32_t value) {
        gex::write_archive_word(record + index * 4, value);
    };
    put(asset, 1, 0x1000000);
    put(asset, 6, 0x201);
    put(layer, 5, 0x7fffffff);
    put(layer, 12, 0x301);
    put(tile, 1, 0x401);
    put(tile, 6, 0x1400000);
    put(tile, 7, 1);
    put(tile, 8, 0x7fffffff);
    PAR_DrawParallax(sectors, asset, 0, 0x20000);
    ok &= draws == 1 && drawn_glob == glob && gex::find_sector_table(glob) == sectors &&
          gex::archive_word(layer + 8) == 2 && gex::archive_word(tile + 32) == 0x80000000u &&
          gex::archive_word(asset + 24) == 0x201 && gex::archive_word(layer + 48) == 0x301 &&
          gex::archive_word(tile + 4) == 0x401;

    EncounterScript state{}, other{};
    gex::push_script_return(&state, glob + 1);
    gex::push_script_return(&other, tile + 1);
    gex::push_script_return(&state, layer + 1);
    ok &= gex::pop_script_return(&state) == layer + 1 && gex::pop_script_return(&other) == tile + 1 &&
          gex::pop_script_return(&state) == glob + 1;
    gex::push_script_return(&state, glob);
    state.state[1] = 0;
    gex::push_script_return(&state, layer);
    ok &= gex::pop_script_return(&state) == layer;
    gex::push_script_return(&other, tile);
    gex::close_script_return_stacks();
    gex::release_sector_table(sectors);
    ok &= !gex::find_sector_table(glob);
    ObjectList typed_list{};
    LST_Init(&typed_list);
    ok &= gex::list_pointer(&typed_list, 0) == &typed_list.tail && !typed_list.tail &&
          gex::list_pointer(&typed_list, 2) == &typed_list;
    unsigned char list_storage[3 * sizeof(void *) + 1]{};
    unsigned char nodes[3][2 * sizeof(void *) + 1]{};
    auto *list = list_storage + 1;
    auto *a = nodes[0] + 1;
    auto *b = nodes[1] + 1;
    auto *c = nodes[2] + 1;
    LST_Init(list);
    LST_AddTail(list, a);
    LST_AddTail(list, b);
    ok &= LST_InsertBefore(b, c) == a && gex::list_pointer(list, 0) == a;
    LST_Remove(a);
    LST_InsertAfter(c, a);
    ok &= gex::list_pointer(list, 0) == c && gex::list_pointer(c, 0) == a;
    LST_Remove(a);
    ok &= LST_RemTail(list) == b && LST_RemTail(list) == c && !LST_RemTail(list) &&
          gex::list_pointer(list, 0) == list + sizeof(void *) && gex::list_pointer(list, 2) == list;
    ok &= test_glob_extras();
    ok &= test_native_texture_loaders();
    ok &= test_native_cache_release();
    ok &= test_native_cache_owners();
    ok &= test_native_unpack();
    ok &= test_native_blocks();
    ok &= test_native_motion_paths();
    if (!ok)
        std::fputs("native archive pointers, fixed-point wrapping or script return lifetimes differ\n", stderr);
    return ok ? 0 : 1;
}
