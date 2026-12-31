#include "gex/platform/video.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_state.h"
#include "gex/game/tile_attributes.h"
#include "gex/engine/archive_file.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/glob_scripts.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/unaligned.h"
#include "gex/game/level_directory.h"
#include "gex/engine/parallax.h"
#include "gex/engine/sound_bank.h"
#include "gex/game/string_resources.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <thread>

bool test_map_resources(void *directory);
bool test_indexed_rasterizer();
bool test_textured_quad_rasterizers();
bool test_vram_upload_queue();
bool test_collision_block_lookup();
bool test_player_boundary_contact();
bool test_sprite_rasterizers_against_original();
bool test_solid_rasterizer();
bool test_presentation_control();
bool test_tile_animation_table();
bool test_graphics_startup();
#ifdef GEX_HAS_MENU_GRAPHICS
bool test_game_over_transition();
#endif
bool test_startup_font(void *idl);
bool test_startup_global_objects();
#if defined(GEX_HAS_LEVEL_SELECTOR) && defined(GEX_HAS_MENU_GRAPHICS)
bool test_level_selector_screen(void *);
#endif
bool test_object_pools();
bool test_glob_extras();
bool test_encounter_script_initialization();
#if defined(GEX_HAS_TITLE_DATA) && defined(GEX_HAS_VOICE_SITUATIONS)
bool test_title_controller();
#endif

extern "C" {
void DefInit(GXObject *, int);
extern gex::LevelState *gBlockAnims;
int collision_resolve_left_wall(GXObject *, void *);
int collision_resolve_right_wall(GXObject *, unsigned short *);
int collision_resolve_left_wall_for_object(GXObject *, unsigned short *);
int collision_resolve_floor(GXObject *, unsigned char *);
int collision_resolve_diagonal_ceiling(GXObject *, unsigned short *);
extern char gex_string_buffer[0x2000];
extern char *STRING_CurrentBufferPtr, *STRING_DEMO, *STRING_PRESSJUMPTOSTART;
extern int STRING_BufferSizeRemaining;
extern volatile int nFileHandles;
extern unsigned char gDemoLevelSequence[71];
extern void *gArchiveFileHandles[8];
extern char gArchiveFileAccessErrorMessage[];
extern int gArchiveFreeMemoryMarker;
extern void *gArchiveAllocationPointers[32];
extern const unsigned char *gIDL;
extern char kStrArchiveStartupAssetsIdlGex000Idl[];
extern int gCurrentLevelIndex, gLevelSecondaryFileLoaded, gLevelFileLoaded;
extern char kStrArchiveRuntimeLEVGex3LEV[32];
extern int gNumReadRequests, gArchiveLevelFileFieldFive, nblocksFree;
int idl_open_archive_file();
void CDIO_CloseFileSystem();
void M1_OpenLevelDirs();
void M1_CloseLevelDirs();
void IDL_SetIdle(int);
int IDL_Resolve();
void IDL_Free();
extern void *gArchiveIdlPointer;
int FILE_Open(void *, void *, int);
int FILE_ReadMaybeFromIDL(void *, void *, unsigned int);
void FILE_Close(void *);
void *MEM_AllocMem(int);
void MEM_DeInit();
void BLOC_OpenBlockSupport();
void BLOC_CloseBlockSupport();
void BLOC_BlockLoader();
void BLOC_FreeBlocks(unsigned char **);
void snd_release_level_sound_blocks(unsigned char **);
void SFX_Open();
void SND_Destroy();
extern const int kLevelStreamingRetryResourceIndexes[3];
}

namespace {

bool write_fixture(const char *path, const void *data, std::size_t size) {
    auto *out = std::fopen(path, "wb");
    if (!out) {
        std::perror(path);
        return false;
    }
    const auto written = std::fwrite(data, 1, size, out);
    return std::fclose(out) == 0 && written == size;
}

struct RemoveFixture {
    const char *path;
    ~RemoveFixture() {
        std::remove(path);
    }
};
using Directory = gex::ArchiveDirectory;
using File = gex::ArchiveFile;

bool test_loaded_blocks(Directory &directory, int index, int block_count, unsigned int root_link,
                        unsigned int packed_position, unsigned int first_word, bool sound_section = false) {
    BLOC_OpenBlockSupport();
    const auto available = nblocksFree;
    std::array<unsigned char, 4> prefix{};
    File file{};
    FILE_Open(&directory, &file, index);
    FILE_ReadMaybeFromIDL(&file, prefix.data(), prefix.size());
    FILE_Close(&file);
    unsigned char **table = nullptr;
    unsigned char *root = nullptr;
    BLOC_LoadBlocks(&directory, index, &table, &root);
    BLOC_BlockLoader();
    const auto *first = table ? reinterpret_cast<const unsigned char *>(table[0]) : nullptr;
    const bool loaded = first && root && nblocksFree == available - block_count && !gNumReadRequests &&
                        !gArchiveLevelFileFieldFive && reinterpret_cast<const unsigned char *>(table) != first &&
                        root == first + (block_count + 1) * 4 && !table[block_count] &&
                        gex::archive_word(root) == root_link && std::equal(prefix.begin(), prefix.end(), first);
    bool resolved = false;
    if (loaded) {
        const auto *pointed = LINK_RESOLVE(table, packed_position);
        unsigned int value = 0;
        std::memcpy(&value, pointed, sizeof(value));
        resolved = value == first_word;
        if (sound_section)
            snd_release_level_sound_blocks(table);
        else
            BLOC_FreeBlocks(table);
    }
    const bool restored = nblocksFree == available;
    BLOC_CloseBlockSupport();
    return loaded && resolved && restored;
}

bool test_file_io() {
    constexpr char path[] = "cdio-fixture/asset.bin";
    const RemoveFixture cleanup{path};
    constexpr std::array<unsigned char, 8> original{{0x80, 0x00, 0xff, 3, 5, 6, 9, 11}};
    if (!write_fixture(path, original.data(), original.size()))
        return false;

#ifdef GEX_HAS_STDIO_ASSETS
    for (const char *invalid : {"", "cdio-fixture", "cdio-fixture/"}) {
        if (void *directory = gex_cdio_open(invalid)) {
            gex_cdio_close(directory);
            std::fprintf(stderr, "CDIO accepted a non-file asset path: '%s'\n", invalid);
            return false;
        }
    }
    void *stdio_file = gex_cdio_open("cdio-fixture/AsSeT.BiN");
    if (!stdio_file)
        return false;
    std::uint32_t count = 0, byte_count = 0;
    unsigned char byte = 0;
    const bool bounded = gex_cdio_seek(stdio_file, 1, AssetOrigin::Begin) && gex_cdio_size(stdio_file, &byte_count) &&
                         byte_count == original.size() && !gex_cdio_seek(stdio_file, UINT32_MAX, AssetOrigin::Begin) &&
                         !gex_cdio_seek(stdio_file, INT64_MAX, AssetOrigin::Current) &&
                         gex_cdio_read(stdio_file, &byte, 1, &count) && count == 1 && byte == original[1];
    if (!gex_cdio_close(stdio_file) || !bounded) {
        std::fputs("CDIO changed the cursor on a size query or out-of-range seek\n", stderr);
        return false;
    }
#endif

    void *file = CDIO_FileOpen("cdio-fixture\\ASSET.BIN");
    const bool registered = nFileHandles == 1 && gArchiveFileHandles[0] == file;
    const auto size = CDIO_FileSize(file);
    std::array<unsigned char, 3> bytes{};
    CDIO_FileRead(file, bytes.data(), bytes.size());
    const bool start = bytes[0] == 0x80 && bytes[1] == 0 && bytes[2] == 0xff;
    CDIO_FileSeek(file, 1, 1);
    CDIO_FileRead(file, bytes.data(), 2);
    const bool middle = bytes[0] == 5 && bytes[1] == 6;
    CDIO_FileSeek(file, INT64_C(0x80000000), 0);
    const bool large_seek = gex_cdio_seek(file, -INT64_C(0x80000000), AssetOrigin::Current);
    unsigned char large_seek_byte = 0;
    CDIO_FileRead(file, &large_seek_byte, 1);
    CDIO_FileSeek(file, -1, 2);
    CDIO_FileRead(file, bytes.data(), bytes.size());
    CDIO_FileClose(file);
    if (!registered || size != original.size() || !start || !middle || !large_seek || large_seek_byte != original[0] ||
        bytes[0] != 11 || bytes[1] != 6 || nFileHandles || gArchiveFileHandles[0]) {
        std::fputs("recovered CDIO did not preserve data, cursor or handle state\n", stderr);
        return false;
    }
    return true;
}

bool test_unaligned_object_relocations() {
    alignas(int) unsigned char asset[gex::retail_block_bytes]{};
    alignas(int) unsigned char script_sector[gex::retail_block_bytes]{};
    auto **table = gex::allocate_sector_table(2);
    if (!table) {
        std::fputs("could not allocate synthetic GLOB sector table\n", stderr);
        return false;
    }
    table[0] = asset;
    table[1] = script_sector;
    const auto put = [&](unsigned offset, uint32_t word) {
        for (unsigned i = 0; i < 4; ++i)
            asset[offset + i] = static_cast<unsigned char>(word >> (i * 8));
    };
    const auto at = [&](unsigned offset) { return gex::archive_word(asset + offset); };
    put(0x12, 0x33); // GLOB animation and script link lists.
    put(0x16, 0x3b);
    put(0x1a, 1);
    put(0x1e, 1);
    put(0x22, 0xf3);
    put(0x32, 0x73);
    put(0x3a, 0x100053);
    gex::write_archive_word(script_sector + 0x52, 0xc);
    gex::write_archive_word(script_sector + 0x56, 0x18);
    gex::write_archive_word(script_sector + 0x5a, 0x12340001);
    put(0x72, 0x83);
    put(0x82, 1);
    put(0x96, 0xc3);
    put(0x9e, 0xf3);
    put(0xc6, 0xd3);
    put(0xd2, 0xe3);
    put(0xe2, 1);
    put(0xe6, 0x00170000);
    put(0xea, 0xfff10000);
    put(0x104, 0x1000000);
    put(0x118, 0x201);
    put(0x230, 0x301);
    put(0x304, 0x13);
    put(0x308, 0xffffffffu);
    put(0x318, 0x1400000);
    put(0x31c, 1);

    auto *parallax = PAR_ResolveParallax(table, 0x101);
    PAR_DrawParallax(table, parallax, 0, 0);
    const auto *packed_glob = LINK_RESOLVE(table, at(0x304));
    const auto *glob = gex::find_glob(packed_glob);
    auto *scripts = gex::first_glob_script_set(glob);
    GXObject object{};
    object.set_load_data(glob);
    DefInit(&object, 0);
    auto *first = static_cast<unsigned char *>(object.script_ptr(0));
    auto *second = static_cast<unsigned char *>(object.script_ptr(1));
    object.gob_xScale = object.gob_yScale = 0x10000;
    int hotspot_x{}, hotspot_y{};
    const bool hotspot = GOB_GetHotSpot(&object, 0, 0, &hotspot_x, &hotspot_y) && hotspot_x == 23 * 0x10000 &&
                         hotspot_y == -15 * 0x10000;
    object.gob_flags |= 0x80000000u;
    const bool flipped_hotspot = GOB_GetHotSpot(&object, 0, 0, &hotspot_x, &hotspot_y) && hotspot_x == -23 * 0x10000 &&
                                 hotspot_y == -15 * 0x10000 && !GOB_GetHotSpot(&object, 0, 1, &hotspot_x, &hotspot_y);
    const bool ok = at(0x118) == 0x201 && at(0x230) == 0x301 && at(0x304) == 0x13 && at(0x320) == 1 && glob &&
                    glob->asset == asset + 0x12 && at(0x12) == 0x33 && at(0x16) == 0x3b && at(0x22) == 0xf3 &&
                    at(0x32) == 0x73 && at(0x3a) == 0x100053 && scripts == script_sector + 0x52 &&
                    gex::archive_word(scripts) == 0xc && gex::archive_word(scripts + 4) == 0x18 &&
                    gex::archive_word(scripts + 8) == 0x12340001 &&
                    gex::glob_script_target(scripts, 0) == script_sector + 0x5e &&
                    gex::glob_script_target(scripts, 1) == script_sector + 0x6a && first == script_sector + 0x5e &&
                    second == script_sector + 0x6a && !gex::glob_script_target(scripts, 2) &&
                    !gex::glob_script_target(scripts, 3) && at(0x72) == 0x83 && at(0x96) == 0xc3 && at(0x9e) == 0xf3 &&
                    at(0xc6) == 0xd3 && at(0xd2) == 0xe3 && at(0x9a) == 0 &&
                    glob->gxlob_anims[0][0]->frames->frames[0] != asset + 0xe2 && hotspot && flipped_hotspot &&
                    at(0xe2) == 1 && at(0xe6) == 0x00170000 && at(0xea) == 0xfff10000;
    gex::release_sector_table(table);
    const bool released = !gex::find_glob(packed_glob);
    if (!ok || !released)
        std::fputs("unaligned object relocations did not preserve links, script targets or archive lifetime\n", stderr);
    return ok && released;
}

bool test_collision_contours() {
    alignas(int) unsigned char storage[17]{}, links[514 * 4]{}, heights[32]{};
    auto *block = storage + 1;
    gex::write_archive_half(block + 2, 0x0102);
    gex::write_archive_word(links + 0x0102 * 4, 1);
    std::fill(std::begin(heights), std::end(heights), 8);
    unsigned char *sectors[]{heights};
    gex::LevelState level{};
    level.sectors = sectors;
    level.contour_links = links;
    auto *saved_level = gBlockAnims;
    auto *saved_player = gPlayerObject;
    const int saved_count = gPlayerTileCollisionContactCount;
    const int saved_surface = gPlayerTileCollisionSurfaceHeight;
    gBlockAnims = &level;
    const struct {
        int (*resolve)(GXObject *, unsigned char *);
        bool player;
        int x, y;
    } cases[]{
        {[](GXObject *o, unsigned char *b) { return collision_resolve_left_wall(o, b); }, true, 0x5fffff, 108 << 16},
        {[](GXObject *o, unsigned char *b) {
             return collision_resolve_right_wall(o, reinterpret_cast<unsigned short *>(b));
         },
         true, 64 << 16, 108 << 16},
        {collision_resolve_floor, true, 69 << 16, 104 << 16},
        {[](GXObject *o, unsigned char *b) {
             return collision_resolve_left_wall_for_object(o, reinterpret_cast<unsigned short *>(b));
         },
         false, 96 << 16, 108 << 16},
        {[](GXObject *o, unsigned char *b) {
             return collision_resolve_right_wall_for_object(o, reinterpret_cast<unsigned short *>(b));
         },
         false, 0x3fffff, 108 << 16},
        {[](GXObject *o, unsigned char *b) {
             return collision_resolve_floor_for_object(o, reinterpret_cast<unsigned short *>(b));
         },
         false, 69 << 16, 104 << 16},
    };
    bool ok = true;
    for (const auto &test : cases) {
        GXObject object{};
        object.gob_xpos = object.gob_extra180[1] = 69 << 16;
        object.gob_ypos = object.gob_extra180[2] = 108 << 16;
        gPlayerObject = test.player ? &object : nullptr;
        gPlayerTileCollisionContactCount = 0;
        gPlayerTileCollisionSurfaceHeight = -1;
        ok &= test.resolve(&object, block) == 1 && object.gob_xpos == test.x && object.gob_ypos == test.y;
    }
    if (ok) {
        const auto flags = gex_tile_attributes[1].flags;
        gex_tile_attributes[1].flags = 0x01000000;
        gex::write_archive_half(block + 6, 1);
        GXObject object{};
        object.gob_ypos = object.gob_extra180[2] = 99 << 16;
        object.gob_extra180[1] = 69 << 16;
        gPlayerObject = nullptr;
        ok &= collision_resolve_diagonal_ceiling(&object, reinterpret_cast<unsigned short *>(block)) == 1 &&
              object.gob_ypos == 101 << 16 && object.gob_bottomEdge == 101 << 16;
        gex_tile_attributes[1].flags = flags;
    }
    gBlockAnims = saved_level;
    gPlayerObject = saved_player;
    gPlayerTileCollisionContactCount = saved_count;
    gPlayerTileCollisionSurfaceHeight = saved_surface;
    if (!ok)
        std::fputs("packed contour IDs or diagonal tile attributes changed collision responses\n", stderr);
    return ok;
}

bool test_unaligned_parallax() {
    alignas(int) unsigned char storage[gex::retail_block_bytes + 1]{};
    auto *asset = storage + 1;
    unsigned char *sectors[]{asset, nullptr};
    auto *parallax = asset + 0x100;
    auto *layer = asset + 0x200;
    auto *tile = asset + 0x300;
    const auto put = [](unsigned char *record, unsigned index, uint32_t value) {
        gex::write_archive_word(record + index * 4, value);
    };
    put(parallax, 1, 0x1000000);
    put(parallax, 6, 0x201);
    put(layer, 1, 0x200000);
    put(layer, 12, 0x301);
    put(tile, 1, 0x401);
    put(tile, 2, 0xffffffffu);
    put(tile, 6, 0x1400000);
    put(tile, 7, 1);
    put(tile, 8, 0xffff);
    PAR_DrawParallax(sectors, parallax, 0, 0);
    const bool boundary = gex::archive_word(tile + 32) == 0x10000 && !gex::archive_word(tile + 12) &&
                          gex::archive_word(layer + 4) == 0x200000;
    put(layer, 6, 0xffc00000u);
    PAR_DrawParallax(sectors, parallax, 0, 0);
    const bool wrapped = gex::archive_word(layer + 4) == 0x1200000 && gex::archive_word(tile + 32) == 1 &&
                         gex::archive_word(tile + 12) == 1 && gex::archive_word(parallax + 24) == 0x201 &&
                         gex::archive_word(layer + 48) == 0x301 && gex::archive_word(tile + 4) == 0x401;
    put(layer, 1, 0);
    put(layer, 6, 0);
    put(layer, 5, 0x7fffffffu);
    put(tile, 8, 0x7fffffffu);
    put(tile, 3, 5);
    PAR_DrawParallax(sectors, parallax, 0, 0x20000);
    const bool overflow = gex::archive_word(layer + 8) == 2 && gex::archive_word(tile + 32) == 0x80000000u &&
                          gex::archive_word(tile + 12) == 5;
    put(tile, 8, 0x10000);
    put(tile, 3, 0x7fffffffu);
    PAR_DrawParallax(sectors, parallax, 0, 0x20000);
    const bool frame_overflow = gex::archive_word(tile + 12) == 0x80000000u;
    if (!boundary || !wrapped || !overflow || !frame_overflow)
        std::fputs("unaligned parallax scrolling, strict frame advance or packed links differ\n", stderr);
    return boundary && wrapped && overflow && frame_overflow;
}

bool test_unaligned_background_frames() {
    alignas(int) unsigned char storage[0x140 + 1]{};
    auto *asset = storage + 1;
    auto *tile = asset;
    auto *glob = asset + 0x20;
    auto *groups = asset + 0x40;
    auto *frames = asset + 0x60;
    auto *frame = asset + 0x80;
    auto *parts = asset + 0xa0;
    auto *part = asset + 0xc0;
    auto *image = asset + 0xe0;
    const auto put_pointer = [&](unsigned char *field, const unsigned char *target) {
        gex::write_archive_word(field, static_cast<uint32_t>(target - asset) | 1u);
    };
    put_pointer(glob, groups);
    put_pointer(groups, frames);
    put_pointer(frames, frame);
    put_pointer(frame + 0x18, parts);
    put_pointer(parts, part);
    put_pointer(part + 8, image);
    unsigned char *sectors[]{asset, nullptr};
    GOB_ResolveLoadObject(sectors, 0x21);
    gex::write_archive_word(tile + 12, 1);
    background_draw_visible_parts(tile, glob, 0, 0);
    const bool fallback = !gex::archive_word(tile + 12);
    gex::write_archive_word(tile + 8, 0xffffffffu);
    gex::write_archive_word(tile + 12, 2);
    background_draw_visible_parts(tile, glob, 0, 0);
    const bool skipped = gex::archive_word(tile + 12) == 2;
    gex::release_glob_runtime(sectors);
    if (!fallback || !skipped)
        std::fputs("unaligned background frame fallback or inactive animation handling differs\n", stderr);
    return fallback && skipped;
}

bool test_mapped_idl() {
    constexpr char path[] = "cdio-idl.bin";
    const RemoveFixture cleanup{path};
    constexpr std::array<unsigned char, 20> file_bytes{};
    static constexpr std::array<unsigned char, 20> mapped_bytes{0, 0, 0, 0, 0xa5};
    if (!write_fixture(path, file_bytes.data(), file_bytes.size()))
        return false;
    std::array<char, sizeof("IDL\\GEX000.IDL")> saved_path{};
    std::memcpy(saved_path.data(), kStrArchiveStartupAssetsIdlGex000Idl, saved_path.size());
    std::strcpy(kStrArchiveStartupAssetsIdlGex000Idl, path);
    const int allocations = gArchiveFreeMemoryMarker;
    gex::bind_asset_memory_mapper(
        +[](void *) -> gex::AssetMemoryView { return {mapped_bytes.data(), mapped_bytes.size()}; });
    idl_open_archive_file();
    const bool mapped =
        gIDL == mapped_bytes.data() && gIDL[4] == 0xa5 && gArchiveFreeMemoryMarker == allocations && !nFileHandles;
    CDIO_CloseFileSystem();
    const bool unmapped = !gIDL && gArchiveFreeMemoryMarker == allocations && mapped_bytes[4] == 0xa5;
    gex::bind_asset_memory_mapper(nullptr);
    idl_open_archive_file();
    const bool copied = gIDL && gIDL != mapped_bytes.data() && !gIDL[4] && gArchiveFreeMemoryMarker == allocations + 1;
    CDIO_CloseFileSystem();
    gex::bind_asset_memory_mapper(
        +[](void *) -> gex::AssetMemoryView { return {mapped_bytes.data(), mapped_bytes.size() - 1}; });
    idl_open_archive_file();
    const bool mismatched =
        gIDL && gIDL != mapped_bytes.data() && !gIDL[4] && gArchiveFreeMemoryMarker == allocations + 1;
    CDIO_CloseFileSystem();
    gex::bind_asset_memory_mapper(nullptr);
    std::memcpy(kStrArchiveStartupAssetsIdlGex000Idl, saved_path.data(), saved_path.size());
    return mapped && unmapped && copied && mismatched && !gIDL && gArchiveFreeMemoryMarker == allocations;
}

bool test_archive_io() {
    std::strcpy(kStrArchiveRuntimeLEVGex3LEV, "cdio-fixture\\GEX%.3d.LEV");
    constexpr char path[] = "cdio-fixture/GEX016.LEV";
    const RemoveFixture cleanup{path};
    constexpr unsigned int payload_word = 0xff030080;
    constexpr unsigned int synthetic_link = 0x100011;
    constexpr unsigned int member_bytes = 2 * 8192;
    std::array<unsigned int, 9 + member_bytes / 4> archive{
        {1, 0, 0, 0, 0, 0, member_bytes, 36, 0, payload_word, 0, 0, synthetic_link}};
    archive[9 + 8192 / 4 + 0x10 / 4] = 0x1234;
    if (!write_fixture(path, archive.data(), sizeof(archive)))
        return false;

    Directory directory{};
    File file{};
    CDIO_OpenDirectory(nullptr, &directory, 16);
    const bool opened = directory.mode == gex::ArchiveMode::PackedFile && directory.count == 1 &&
                        gArchiveFreeMemoryMarker == 1 && gArchiveAllocationPointers[0] == directory.entries;
    FILE_Open(&directory, &file, 1);
    const bool selected = file.size == member_bytes && file.offset == 36 && file.handle == directory.handle;
    unsigned int payload = 0;
    FILE_ReadMaybeFromIDL(&file, &payload, 2);
    const bool first = payload == 0x0080 && file.offset == 38;
    FILE_ReadMaybeFromIDL(&file, reinterpret_cast<unsigned char *>(&payload) + 2, 2);
    const bool second = payload == payload_word && file.offset == 40;
    FILE_Close(&file);
    const bool closed_member = !file.handle && nFileHandles == 1;
    std::array<unsigned int, member_bytes / sizeof(unsigned int)> async_data{};
    const bool pending = !ASYNC_DoneLoading(gLevelDemoSequenceReadRequest);
    ASYNC_LoadFileToMem(&directory, 1, gLevelDemoSequenceReadRequest, async_data.data(), sizeof(async_data));
    const bool completed = ASYNC_DoneLoading(gLevelDemoSequenceReadRequest) &&
                           ASYNC_DoneLoading(gLevelDemoSequenceReadRequest) && nFileHandles == 1 &&
                           std::equal(async_data.begin(), async_data.end(), archive.begin() + 9);
    unsigned char *table_sentinel = nullptr;
    unsigned char root_sentinel = 0;
    auto *missing_table = &table_sentinel;
    auto *missing_root = &root_sentinel;
    const bool skipped_empty = !M1_OpenLevelFile(&directory, 0, &missing_table, &missing_root) &&
                               missing_table == &table_sentinel && missing_root == &root_sentinel && !gNumReadRequests;
    const bool blocks = test_loaded_blocks(directory, 1, 2, synthetic_link, synthetic_link, 0x1234, true);
    CDIO_CloseDirectory(&directory);
    const bool closed_archive = directory.mode == gex::ArchiveMode::Closed && !directory.handle && !nFileHandles &&
                                !gArchiveFreeMemoryMarker && !gArchiveAllocationPointers[0];

    Directory loose{0, nullptr, nullptr, gex::ArchiveMode::LooseFiles};
    FILE_Open(&loose, &file, 16);
    unsigned int count = 0;
    FILE_ReadMaybeFromIDL(&file, &count, sizeof(count));
    const bool opened_loose = file.directory == &loose && file.size == sizeof(archive) && count == 1 &&
                              file.offset == sizeof(count) && gArchiveFileHandles[0] == file.handle;
    FILE_Close(&file);
    gex::ArchiveReadRequest loose_request;
    std::array<unsigned int, (member_bytes + 0x800) / sizeof(unsigned int)> loose_data{};
    ASYNC_LoadFileToMem(&loose, 16, &loose_request, loose_data.data(), sizeof(loose_data));
    const bool ready_loose = std::equal(archive.begin(), archive.end(), loose_data.begin()) && nFileHandles == 1;
    const bool completed_loose =
        ASYNC_DoneLoading(&loose_request) && ASYNC_DoneLoading(&loose_request) && !nFileHandles;
    constexpr char small_path[] = "cdio-fixture/GEX017.LEV";
    const RemoveFixture cleanup_small{small_path};
    const bool skipped_small_loose = write_fixture(small_path, &count, sizeof(count)) &&
                                     !M1_OpenLevelFile(&loose, 17, &missing_table, &missing_root) &&
                                     missing_table == &table_sentinel && missing_root == &root_sentinel &&
                                     !nFileHandles;
    CDIO_CloseDirectory(&loose);
    const bool closed_loose =
        !file.directory && !file.handle && !loose.handle && loose.mode == gex::ArchiveMode::Closed && !nFileHandles;

    const auto *memory = static_cast<unsigned int *>(MEM_AllocMem(16));
    const bool zeroed = memory && !memory[0] && !memory[1] && !memory[2] && !memory[3];
    MEM_DeInit();
    if (!opened || !selected || !first || !second || !closed_member || !pending || !completed || !skipped_empty ||
        !skipped_small_loose || !blocks || !closed_archive || !opened_loose || !ready_loose || !completed_loose ||
        !closed_loose || !zeroed || gArchiveFreeMemoryMarker || gArchiveAllocationPointers[0]) {
        std::fputs("recovered LEV loader did not preserve table, payload, or allocation state\n", stderr);
        return false;
    }
    return true;
}

bool test_retail_lev_archive(Directory &directory) {
    File section{};
    if (directory.count < 4) {
        std::fputs("retail graveyard LEV is missing its tile-map section\n", stderr);
        return false;
    }
    FILE_Open(&directory, &section, 4);
    const bool location = section.size == 0x4c000 && section.offset == 0x54800;
    unsigned int link = 0;
    if (location) {
        section.offset += 0x9c;
        FILE_ReadMaybeFromIDL(&section, &link, sizeof(link));
    }
    FILE_Close(&section);
    const bool blocks = location && test_loaded_blocks(directory, 4, 38, 0x01100841, 0x01100845, 12240u << 16);
    const bool resources = blocks && test_map_resources(&directory);
    if (location && link == 0x01100841 && resources)
        return true;
    std::fputs("retail graveyard LEV section, root link, or resources did not match\n", stderr);
    return false;
}

bool test_retail_lev() {
    Directory directory{};
    CDIO_OpenDirectory(nullptr, &directory, 16);
    const bool resources = test_retail_lev_archive(directory);
    CDIO_CloseDirectory(&directory);
    if (nFileHandles || gArchiveFreeMemoryMarker) {
        std::fputs("retail graveyard LEV did not release its handles and allocations\n", stderr);
        return false;
    }
    return resources;
}

bool test_retail_idle_archive() {
    BLOC_OpenBlockSupport();
    const auto available = nblocksFree;
    IDL_SetIdle(25);
    BLOC_BlockLoader();
    const bool loaded = IDL_Resolve() && gArchiveIdlPointer && !gNumReadRequests && nblocksFree == available - 3;
    const auto *idle = gArchiveIdlPointer;
    IDL_SetIdle(25);
    const bool retained = gArchiveIdlPointer == idle && !gNumReadRequests;
    IDL_Free();
    const bool released = !gArchiveIdlPointer && nblocksFree == available;
    BLOC_CloseBlockSupport();
    if (loaded && retained && released)
        return true;
    std::fputs("recovered idle archive did not resolve, retain or release the Graveyard animation\n", stderr);
    return false;
}

bool test_retail_level_directories() {
    gCurrentLevelIndex = 3;
    M1_OpenLevelDirs();
    auto *level = gLevelDir;
    const auto *extra = gIDLDir;
    const bool opened = gLevelSecondaryFileLoaded && gLevelFileLoaded && level->count >= 4 && level->entries &&
                        level->handle && level->mode == gex::ArchiveMode::PackedFile && extra->count > 0 &&
                        extra->entries && !extra->handle && extra->mode == gex::ArchiveMode::MemoryImage;
    const bool loaded = opened && test_retail_lev_archive(*level) && test_retail_idle_archive();
    M1_CloseLevelDirs();
    const bool closed = !level->handle && !extra->handle && !level->entries && !extra->entries &&
                        !gLevelSecondaryFileLoaded && !gLevelFileLoaded;
    gCurrentLevelIndex = 0;
    if (loaded && closed)
        return true;
    std::fputs("recovered level directory selection or cleanup differs\n", stderr);
    return false;
}

bool test_retail_demo_recordings() {
    constexpr std::size_t lengths[] = {1381, 967, 913};
    constexpr std::uint32_t signatures[] = {0xa1bf081b, 0xe4c3d62b, 0x2d7898dc};
    std::array<unsigned char, 0x3800> recording;
    for (unsigned i = 0; i < 3; ++i) {
        recording.fill(0x5a);
        ASYNC_LoadFileToMem(gArchiveIdlDirectory, kLevelStreamingRetryResourceIndexes[i], gLevelDemoSequenceReadRequest,
                            recording.data(), recording.size());
        std::uint32_t hash = 2166136261u;
        for (std::size_t j = 0; j < lengths[i]; ++j)
            hash = (hash ^ recording[j]) * 16777619u;
        if (!ASYNC_DoneLoading(gLevelDemoSequenceReadRequest) || hash != signatures[i] ||
            !std::all_of(recording.begin() + lengths[i], recording.end(),
                         [](unsigned char value) { return value == 0x5a; })) {
            std::fprintf(stderr, "recovered retail demo read differs for LEV file %d\n",
                         kLevelStreamingRetryResourceIndexes[i]);
            return false;
        }
    }
    return true;
}

bool test_selector_background(void *idl) {
    Directory directory{};
    CDIO_OpenDirectory(idl, &directory, 3);
    BLOC_OpenBlockSupport();
    const auto available = nblocksFree;
    unsigned char **table = nullptr;
    unsigned char *root = nullptr;
    BLOC_LoadBlocks(&directory, 1, &table, &root);
    BLOC_BlockLoader();
    bool resolved = false;
    if (table && root && !gNumReadRequests) {
        const auto link = gex::archive_word(root);
        const auto *asset = LINK_RESOLVE(table, link);
        const auto animation_link = gex::archive_word(asset);
        const auto script_link = gex::archive_word(asset + 4);
        const auto *background = GOB_ResolveLoadObject(table, link);
        resolved = background && background->asset == asset && background->group_count && background->gxlob_anims[0] &&
                   script_link && background->gxlob_scripts && gex::archive_word(asset) == animation_link &&
                   gex::archive_word(asset + 4) == script_link &&
                   background->gxlob_version == gex::archive_word(asset + 8);
        BLOC_FreeBlocks(table);
        resolved &= !gex::find_glob(asset);
    }
    const bool released = nblocksFree == available;
    BLOC_CloseBlockSupport();
    CDIO_CloseDirectory(&directory);
    if (!resolved || !released)
        std::fputs("recovered level-selector background did not resolve and release\n", stderr);
    return resolved && released;
}

bool test_retail_startup_assets(const char *metadata = nullptr, bool load_recordings = false) {
    if (metadata && !gex::load_retail_level_data(metadata))
        return false;
    if (!idl_open_archive_file()) {
        std::fputs("recovered startup could not open the IDL\n", stderr);
        return false;
    }
    const bool loaded =
        gIDL && !nFileHandles && gArchiveFreeMemoryMarker == 1 && test_startup_font(gArchiveIdlDirectory) &&
        test_startup_global_objects() && test_selector_background(gArchiveIdlDirectory) &&
        (!load_recordings || test_retail_demo_recordings()) && (!metadata || test_retail_level_directories());
    const bool font_released = !nFileHandles && gArchiveFreeMemoryMarker == 1;
    CDIO_CloseFileSystem();
    const bool ok = loaded && font_released && !gIDL && !nFileHandles && !gArchiveFreeMemoryMarker;
    if (!ok)
        std::fputs("recovered startup IDL or font did not load and release cleanly\n", stderr);
    return ok;
}

bool test_retail_demo_sequence(const char *path) {
    if (!gex::load_retail_demo_sequence(path))
        return false;
    const auto *sequence = gDemoLevelSequence;
    if (sequence[1] == 0x8b && sequence[67] == 0x86 && sequence[68] == 0 && sequence[69] == 0x45 && sequence[70] == 0)
        return true;
    std::fputs("recovered demo level sequence does not preserve the two original branches\n", stderr);
    return false;
}

bool test_retail_strings(const char *path) {
    if (!gex::load_retail_strings(path))
        return false;
    const auto hash = [](const char *text, std::size_t count) {
        std::uint32_t result = 2166136261u;
        for (std::size_t i = 0; i < count; ++i)
            result = (result ^ static_cast<unsigned char>(text[i])) * 16777619u;
        return result;
    };
    if (STRING_CurrentBufferPtr == gex_string_buffer + 500 && STRING_BufferSizeRemaining == 0x2000 - 500 &&
        hash(gex_string_buffer, 500) == 0x95da61e3u && STRING_DEMO &&
        hash(STRING_DEMO, std::strlen(STRING_DEMO) + 1) == 0xe7e16036u && STRING_PRESSJUMPTOSTART &&
        hash(STRING_PRESSJUMPTOSTART, std::strlen(STRING_PRESSJUMPTOSTART) + 1) == 0xa04a4b2bu)
        return true;
    std::fputs("recovered string initialization did not preserve the retail prompt table\n", stderr);
    return false;
}

bool test_retail_sound_bank(const char *path) {
    if (!gex::load_retail_sound_sizes(path))
        return false;
    SFX_Open();
    if (!gSFXTable)
        return false;
    unsigned long offset = 0;
    bool pointers = gSNDPointerArray[1] == gSFXTable && gSNDPointerArray[2] == gSFXTable + 2452;
    for (unsigned i = 0; i < gex::sound_count; ++i) {
        pointers = pointers && gSNDPointerArray[i] == gSFXTable + offset;
        offset += gSndSizes[i];
    }
    std::uint32_t hash = 2166136261u;
    for (uint32_t i = 0; i < gex_sound_bank_bytes; ++i)
        hash = (hash ^ gSFXTable[i]) * 16777619u;
    SND_Destroy();
    if (pointers && offset == 1640714 && hash == 0xee1a8d6au && !gSFXTable && !nFileHandles)
        return true;
    std::fputs("recovered sound bank did not preserve the retail samples or release its resources\n", stderr);
    return false;
}

} // namespace

int main(int argc, char **argv) {
    if (argc == 2 && std::strcmp(argv[1], "--collision-contours") == 0)
        return test_collision_contours() ? 0 : 1;
#if defined(GEX_HAS_TITLE_DATA) && defined(GEX_HAS_VOICE_SITUATIONS)
    if (argc == 3 && std::strcmp(argv[1], "--retail-title") == 0)
        return gex::load_retail_strings(argv[2]) && test_title_controller() ? 0 : 1;
#endif
#if defined(GEX_HAS_LEVEL_SELECTOR) && defined(GEX_HAS_MENU_GRAPHICS)
    if (argc == 2 && std::strcmp(argv[1], "--retail-selector") == 0) {
        if (!idl_open_archive_file())
            return 1;
        const bool ok = test_level_selector_screen(gArchiveIdlDirectory);
        CDIO_CloseFileSystem();
        return ok && !nFileHandles && !gArchiveFreeMemoryMarker ? 0 : 1;
    }
#endif
    if (argc == 2 && std::strcmp(argv[1], "--retail") == 0)
        return test_retail_startup_assets() && test_retail_lev() ? 0 : 1;
    if (argc == 3 && std::strcmp(argv[1], "--retail") == 0)
        return test_retail_startup_assets(argv[2]) ? 0 : 1;
    if (argc == 4 && std::strcmp(argv[1], "--retail") == 0)
        return test_retail_demo_sequence(argv[3]) && test_retail_startup_assets(argv[2], true) ? 0 : 1;
    if (argc == 3 && std::strcmp(argv[1], "--retail-sfx") == 0)
        return test_retail_sound_bank(argv[2]) ? 0 : 1;
    if (argc == 3 && std::strcmp(argv[1], "--retail-strings") == 0)
        return test_retail_strings(argv[2]) ? 0 : 1;
    if (argc == 2 && std::strcmp(argv[1], "--retail-window") == 0) {
        auto window = gex::VideoWindow::create();
        if (!window)
            return 1;
        gex::bind_video_window(window.get());
        const bool ok = test_retail_lev();
        gex::bind_video_window(nullptr);
        while (ok && window->pump()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(16));
        }
        return ok ? 0 : 1;
    }
    if (argc != 1) {
        std::fputs("usage: gex_cdio_test [--retail [level metadata file [demo sequence file]] | "
                   "--retail-selector | --retail-title string file | --retail-window | "
                   "--retail-sfx sound size file | --retail-strings string file | --collision-contours]\n",
                   stderr);
        return 2;
    }
    return test_file_io() && test_mapped_idl() && test_archive_io() && test_unaligned_object_relocations() &&
                   test_unaligned_parallax() && test_unaligned_background_frames() && test_glob_extras() &&
                   test_collision_block_lookup()
#ifdef GEX_RENDERER_SOFTWARE
                   && test_indexed_rasterizer() && test_sprite_rasterizers_against_original() &&
                   test_textured_quad_rasterizers() && test_vram_upload_queue() && test_solid_rasterizer() &&
                   test_presentation_control() && test_graphics_startup()
#endif
                   && test_tile_animation_table() && test_object_pools() && test_player_boundary_contact() &&
                   test_encounter_script_initialization()
#if defined(GEX_HAS_MENU_GRAPHICS) && defined(GEX_RENDERER_SOFTWARE)
                   && test_game_over_transition()
#endif
               ? 0
               : 1;
}
