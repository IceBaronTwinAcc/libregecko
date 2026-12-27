#include "gex/engine/block_requests.h"
#include "gex/engine/native_draw_cache.h"
#include "gex/engine/native_lists.h"
#include "gex/engine/graphics_storage.h"
#include "gex/game/level_state.h"
#include "gex/game/input_api.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/terrain_tiles.h"
#include "gex/game/level_intros.h"
#include "gex/game/object_storage.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/vram_uploads.h"
#include "gex/platform/video.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

using gex::vram;
using gex::vram_height;
using gex::vram_pitch;

} // namespace

#include "gex/game/map_groups.h"
#include "gex/game/object.h"

extern "C" {
extern int gCurrentLevelIndex, M1_IsLoadingMapLevel, gLevelStreamLoadStage, gLevelStreamingLevelIndex;
extern gex::LevelState *gBlockAnims;
extern int gGameFrameCounter;
extern int gPlayerBoundaryUpdateFrame;
extern GXObject *gPlayerBoundaryObject;
unsigned int player_update_boundary_contact_and_get_previous(GXObject *);
extern int gCameraScrollDeltaX, gLevelCameraStateFlag;
extern volatile int gCameraXPosition, gCameraYPosition;
extern int gGraphicsRenderMode, gGraphicsViewportWidth, gGraphicsTilePixelSize, gGraphicsViewportHeight;
extern int gGraphicsFramebufferWidth, gGraphicsFramebufferHeight;
extern unsigned char *gTileSourcePalette;
extern int gGraphicsTilesPointer, gGraphicsTilesStateFlagSlot2;
extern int gTileSourceX, gTileSourceY, gTileDestinationX, gTileDestinationY, gTileDrawHeight, gTileDrawWidth;
extern int gTileRendererUnknownMode, gGraphicsRedrawRequested;
extern int *gGraphicsGraphicsQueueSpriteDrawPacketsTable;
extern unsigned short gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag;
extern unsigned int gGraphicsGraphicsResolveSpriteModulationColorStateFlag;
extern unsigned char gPaletteFadeInitialBlue;
unsigned int graphics_resolve_sprite_modulation_color(unsigned int);
void flashing_graphics_inner_two(int *, int *, int);
int math_sample_half_turn_wave_over_interval(int, int, int);
void graphics_reset_neutral_modulation();
void graphics_step_color_transition();
void GFX_Fade(int, int, int, int, int, int, int);
extern int gObjectPalWaitFadeStateFlag;
extern int gCelDrawBuffers[2];
extern signed char gCelDrawBufferIndex;
extern int *gGraphicsCelDrawBufferPointer;
extern unsigned char gGraphicsFrameRedrawPending;
extern volatile unsigned gGraphicsFlushSuppressed, gGraphicsFlushCount;
extern int *gDraw4Data, *gDrawunk4Data;
extern int gDraw4Ptr, gDrawunk4Ptr;
extern int *gTileDrawArenaEnd, *gTileDrawArenaStart, *gTileDrawPacketCursor;
extern int gGraphicsGraphicsFrameViewportInitializationStateFlag;
extern int gGraphicsGfxStateFlag;
extern unsigned int gGraphicsActiveBufferIndex;
extern unsigned char gGraphicsDisplayViewports[2][0x14], gGraphicsDrawEnvironments[2][0x5c];
extern char gGraphicsInitialized;
extern int nblocksFree;
extern int gNumReadRequests;

void BLOC_OpenBlockSupport();
void BLOC_CloseBlockSupport();
void BLOC_BlockLoader();
void rm_load_textures(void *, unsigned int);
void gob_load_textures(void *, unsigned int);
void camera_apply_scroll_and_clamp();
void camera_restore_scroll_origin();
void SetTileToAlternate(unsigned int, unsigned int);
void RM_LinkLoPriCels();
void RM_LinkHiPriCels();
int graphics_init_vram_and_modulation_table();
void graphics_reset_draw_packet_pool();
void gfx_initialize_render_surfaces();
void gfx_open_graphics(int);
void gfx_close_graphics();
void graphics_clear_frame_and_reset_window_flag();
void TXT_LoadFont(void *, void *, int);
void TXT_UnloadFont(void *);
void TXT_DrawPrintP(int, int, char *, int);
void TXT_DrawPrintFP(int, int, const char *, ...);
int TXT_PixelLength(char *);
void floating_score_text_draw(int *);
void HUDDraw(GXObject *);
void InitPlayer();
void object_214_init(GXObject *, int);
extern int gPlayerPauseInputEdgeConsumed, gPlayerPauseInputReleaseSeen, gGameWorldFreezeCount,
    gLevelPlayerFaceSupportTransitionsStateFlag;
extern int gPlayerPauseEffectFrameIndex, gPlayerPauseEffectSpawnIndex, gGamePauseEffectSpawnTimer;
void ProcessPaused(int *);
extern int gGraphicsTxtCounter, gGraphicsTxtStateFlagSlot2;
extern int *gObjectFloatingScoreTextMotionAnchor;
extern void *gGraphicsTxtStateFlag;
extern void *gScriptCurrentGlob;
extern unsigned char **gArchiveCurrentObjectLoadBuffer;
extern unsigned char *pGlobOffset;
void LoadGex();
int GX_Resolve();
void level_release_loaded_data_blocks();
void DRAW_Init();
void draw_cache_clear(int);
void CEL_DrawCels(int);
void graphics_request_redraw(int);
void GXINP_InitPads();
void draw_tiles_inner_one(void *);
void draw_tiles_inner_two(void *);
void draw_tiles_inner_three(void *);
void draw_tiles_inner_four(void *);
void draw_tiles_inner_five(void *);
void draw_tiles_inner_six(void *);
void draw_text_background_box(int, int, unsigned int, int, int, int);

using TileDraw = void (*)(void *);
}

bool test_collision_block_lookup() {
    int map[0x2c / sizeof(int) + 4]{};
    map[1] = map[2] = 512 << 16;
    map[3] = map[4] = 2;
    alignas(int) unsigned short block[4 + 8 * 8]{};
    block[4 + 2 * 8 + 1] = (1 << 5) | 3;
    map[0x2c / sizeof(int) + 3] = 0x200001;
    alignas(int) unsigned short empty_tile[8]{}, tiles[4 * 8]{};
    empty_tile[3] = 0x109;
    tiles[3 * 8 + 3] = 0x4321;
    tiles[3 * 8 + 5] = 0x8102;
    unsigned char *sectors[]{reinterpret_cast<unsigned char *>(empty_tile), reinterpret_cast<unsigned char *>(tiles),
                             reinterpret_cast<unsigned char *>(block)};
    const unsigned char row_links[]{1, 0, 0, 0, 1, 0, 0x10, 0};
    gex::LevelState level{};
    level.map = reinterpret_cast<unsigned char *>(map);
    level.sectors = sectors;
    level.block_row_links = row_links;

    const bool ok = M1_GetBlockAttributeIDAtPos(&level, 288 << 16, 320 << 16) == 0x4321 &&
                    M1_GetBlockAttributeIDAtPos(&level, 0, 0) == 0x109 &&
                    M1_GetBlockAttributeIDAtPos(&level, 0, 512 << 16) == 4;
    auto *previous = gBlockAnims;
    gBlockAnims = &level;
    const bool object_lookup =
        GOB_GetBlockAddress(&level, 288 << 16, 320 << 16) == reinterpret_cast<const unsigned char *>(tiles + 3 * 8) &&
        GOB_GetBlockAddress(&level, -1, 0) == reinterpret_cast<const unsigned char *>(empty_tile);
    SetTileToAlternate(288 << 16, 320 << 16);
    SetTileToAlternate(0, 0);
    gBlockAnims = previous;
    const bool alternate = block[4 + 2 * 8 + 1] == 0x8102 && map[0x2c / sizeof(int) + 3] == 0x200001;
    if (!ok || !object_lookup || !alternate)
        std::fputs("recovered collision lookup or alternate tile update differs\n", stderr);
    return ok && object_lookup && alternate;
}

#ifdef GEX_RENDERER_SOFTWARE
bool test_indexed_rasterizer() {
    constexpr int texture = 320;
    constexpr int palette = 480 * vram_pitch;
    vram.back() = 0xffff;
    if (!graphics_init_vram_and_modulation_table() || vram.back() != 0) {
        std::fputs("recovered VRAM initialization failed\n", stderr);
        return false;
    }
    gGraphicsTilePixelSize = 0;
    gTileSourcePalette = reinterpret_cast<unsigned char *>(vram.data() + texture);
    vram[texture] = 0x3210;
    vram[texture + vram_pitch] = 0x0123;
    vram[palette + 1] = 0x001f;
    vram[palette + 2] = 0x03e0;
    vram[palette + 3] = 0x7c00;
    constexpr std::uint16_t background = 0x1084;
    vram[0] = vram[1] = vram[2] = vram[3] = background;
    vram[vram_pitch] = vram[vram_pitch + 1] = vram[vram_pitch + 2] = background;
    // The first texel is clipped at x=-1. Index zero leaves the destination intact.
    std::array<std::uint32_t, 5> sprite{
        {0xffffff, 0x64808080, 0x0000ffff, static_cast<unsigned>(palette / 16) << 16, 0x00020004}};
    alignas(std::uint32_t) unsigned char packed[sizeof(sprite) + 1];
    std::memcpy(packed + 1, sprite.data(), sizeof(sprite));
    draw_tiles_inner_one(packed + 1);
    const bool correct = vram[0] == 0x001f && vram[1] == 0x03e0 && vram[2] == 0x7c00 && vram[3] == background &&
                         vram[vram_pitch] == 0x03e0 && vram[vram_pitch + 1] == 0x001f &&
                         vram[vram_pitch + 2] == background;
    if (!correct) {
        std::fputs("recovered indexed rasterizer did not preserve clipping or transparency\n", stderr);
        return false;
    }

    sprite[1] = 0x64408040;
    std::memcpy(packed + 1, sprite.data(), sizeof(sprite));
    draw_tiles_inner_one(packed + 1);
    const bool modulated =
        vram[0] == 0x000f && vram[1] == 0x03e0 && vram[2] == 0x3c00 && vram[vram_pitch + 2] == background;
    if (!modulated)
        std::fputs("recovered indexed rasterizer did not apply color modulation\n", stderr);
    return modulated;
}

bool test_vram_upload_queue() {
    constexpr auto words = (sizeof(VramUpload) + sizeof(int) - 1) / sizeof(int);
    auto *const saved_end = gTileDrawArenaEnd;
    auto *const saved_begin = gTileDrawArenaStart;
    auto *const saved_cursor = gTileDrawPacketCursor;
    int arena[2 * words + 1]{};
    gTileDrawArenaEnd = arena + 2 * words + 1;
    gTileDrawArenaStart = arena;
    gTileDrawPacketCursor = arena + words;

    DrawCacheEntry cache{};
    cache.pos = {64, 256};
    const unsigned char tile[]{0xff, 0xff, 4, 1};
    const unsigned short texture[]{0x1234, 0x2345, 0x3456, 0x4567};
    alignas(unsigned short) unsigned char packed[sizeof(texture) + 1];
    std::memcpy(packed + 1, texture, sizeof(texture));

    process_tile_data(&cache, tile, packed + 2, 0, 1);
    const unsigned short replacement = 0x5678;
    queue_vram_upload({65, 257, 1, 1}, &replacement);
    const bool queued = first_vram_upload() == arena + words && last_vram_upload() == arena && cache.clut == 0x91 &&
                        cache.field12 == 2 && cache.field13 == 1;
    submit_vram_uploads();

    gTileDrawPacketCursor = arena + 2 * words;
    const bool exact_fit = reserve_draw_words(1) == arena + 2 * words && gTileDrawPacketCursor == gTileDrawArenaEnd &&
                           reserve_draw_words(1) == arena;

    cache.pos = {64, 258};
    const unsigned char compressedTile[]{0x25, 0, 4, 1};
    process_tile_data(&cache, compressedTile, packed, 36, 1);
    submit_vram_uploads();

    gTileDrawArenaEnd = saved_end;
    gTileDrawArenaStart = saved_begin;
    gTileDrawPacketCursor = saved_cursor;
    const auto *dest = vram.data() + 257 * vram_pitch + 65;
    const bool ok = queued && exact_fit && !first_vram_upload() && !last_vram_upload() && dest[0] == replacement &&
                    std::equal(texture + 1, texture + 4, dest + 1) &&
                    std::equal(texture, texture + 4, dest + 2 * vram_pitch);
    if (!ok)
        std::fputs("wrapped texture upload queue did not preserve rectangle or FIFO order\n", stderr);
    return ok;
}

bool test_textured_quad_rasterizers() {
    constexpr int texture = 256, palette = 480 * vram_pitch;
    constexpr int x = 9, y = 16;
    constexpr uint16_t background = 0x1084, foreground = 0x83e0;
    const auto xy = [](unsigned a, unsigned b) { return a | (b << 16); };
    gGraphicsRenderMode = 0;
    gGraphicsViewportWidth = 320;
    gGraphicsTilePixelSize = 8;
    gGraphicsViewportHeight = 232;
    for (unsigned mode : {1u, 2u}) {
        const auto texel = mode == 1 ? uint16_t{0x0101} : foreground;
        for (int row = 0; row < 8; ++row)
            std::fill_n(vram.data() + row * vram_pitch + texture, 16, texel);
        vram[palette + 1] = foreground;
        for (unsigned style = 0; style < 3; ++style) {
            const bool blend = style == 1;
            const unsigned opacity = style == 2 ? 128 : 0;
            for (int row = -1; row <= 2; ++row)
                std::fill_n(vram.data() + (y + row) * vram_pitch + x - 1, 4, background);
            const uint32_t packet[]{
                0xaaffffff,       blend ? 0x2e808080u : 0x2c808080u,
                xy(x, y),         xy(0x0101, palette / 16),
                xy(x + 2, y),     xy(0x0103, 4 | (mode << 7)),
                xy(x, y + 2),     xy(0x0301, opacity),
                xy(x + 2, y + 2), 0x0303,
            };
            std::memcpy(gex::draw_packets, packet, sizeof(packet));
            tile_draw_packet_chain(0);
            const uint16_t drawn =
                opacity ? 0x0a42 : blend ? ((foreground >> 1) & 0x3def) + ((background >> 1) & 0x3def) : foreground;
            for (int row = -1; row <= 2; ++row) {
                for (int col = -1; col <= 2; ++col) {
                    const auto expected = row >= 0 && row < 2 && col >= 0 && col < 2 ? drawn : background;
                    const auto actual = vram[(y + row) * vram_pitch + x + col];
                    if (actual != expected) {
                        std::fprintf(stderr, "quad mode %u style %u (%d, %d): %04x != %04x\n", mode, style, col, row,
                                     actual, expected);
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

bool test_sprite_rasterizers_against_original() {
    constexpr int texture = 320;
    constexpr int palette = 480 * vram_pitch;
    if (!graphics_init_vram_and_modulation_table()) {
        std::fputs("recovered VRAM initialization failed\n", stderr);
        return false;
    }
    gTileSourcePalette = reinterpret_cast<unsigned char *>(vram.data() + texture);
    for (unsigned row = 0; row < 16; ++row) {
        for (unsigned col = 0; col < 24; ++col) {
            gTileSourcePalette[row * vram_pitch * 2 + col] = (row + col) % 3 ? (row * 19 + col * 31) & 255 : 0;
        }
    }
    for (unsigned i = 1; i < 256; ++i)
        vram[palette + i] = ((i * 137) & 0x7fff) | (i % 7 == 0 ? 0x8000 : 0);

    struct Pair {
        short x, y;
    };
    struct Sprite {
        std::uint32_t tag, color;
        Pair position;
        std::uint8_t u, v;
        std::uint16_t clut;
        Pair size;
    };
    static_assert(sizeof(Sprite) == 20, "recovered sprite packet layout");
    const Pair positions[]{{-3, -3}, {-1, 2}, {1, 1}, {3, 3}, {8, 6}, {9, 2}, {2, 7}, {0, 0}};
    const Pair sizes[]{{0, 3}, {3, 0}, {1, 1}, {2, 3}, {5, 5}, {11, 11}};
    gGraphicsRenderMode = 1;
    gGraphicsViewportWidth = 9;
    gGraphicsTilePixelSize = 1;
    gGraphicsViewportHeight = 7;
    gGraphicsFramebufferWidth = 8;
    gGraphicsFramebufferHeight = 6;

    std::uint32_t hash = 2166136261u;
    const auto mix = [&](std::uint32_t value) { hash = (hash ^ value) * 16777619u; };
    bool correct = true;
    struct RasterCase {
        TileDraw draw;
        std::uint32_t color, signature;
        unsigned bpp, sources;
        bool continue_hash;
    };
    const RasterCase cases[]{
        {draw_tiles_inner_two, 0x64808080u, 0x261c3c0cu, 8, 1, false},
        {draw_tiles_inner_two, 0x64408040u, 0xf9677c7fu, 8, 1, true},
        {draw_tiles_inner_five, 0x66808080u, 0xd0f0235fu, 8, 1, false},
        {draw_tiles_inner_five, 0x66408040u, 0x19713e0cu, 8, 1, true},
        {draw_tiles_inner_four, 0x66808080u, 0x84e930fcu, 4, 2, false},
        {draw_tiles_inner_four, 0x66408040u, 0xccb432a3u, 4, 2, true},
        {draw_tiles_inner_six, 0x66808080u, 0xd6d014c3u, 16, 2, false},
        {draw_tiles_inner_three, 0x64808080u, 0x318ac74au, 16, 2, false},
        {draw_tiles_inner_three, 0x64406040u, 0xecc68945u, 16, 2, false},
        {draw_tiles_inner_three, 0x64806080u, 0x318ac74au, 16, 2, false},
    };
    for (const auto &test : cases) {
        if (!test.continue_hash)
            hash = 2166136261u;
        if (test.bpp == 16)
            for (int row = 0; row < 16; ++row)
                vram[row * vram_pitch + texture + 2] = 0;
        const auto clut = static_cast<std::uint16_t>(test.bpp == 16 ? 0 : palette / 16);
        for (auto position : positions) {
            for (auto size : sizes) {
                for (unsigned i = 0; i < test.sources; ++i) {
                    for (int row = 0; row < 8; ++row)
                        std::fill_n(vram.data() + row * vram_pitch, 10, 0x1084);
                    gGraphicsTilesPointer = gGraphicsTilesStateFlagSlot2 = 0;
                    Sprite sprite{0xffffff, test.color, position, static_cast<std::uint8_t>(2 + i), 1, clut, size};
                    alignas(Sprite) unsigned char packed[sizeof(Sprite) + 1];
                    std::memcpy(packed + 1, &sprite, sizeof(sprite));
                    test.draw(packed + 1);
                    for (int row = 0; row < 8; ++row)
                        for (int col = 0; col < 10; ++col)
                            mix(vram[row * vram_pitch + col]);
                    for (int scratch : {gGraphicsTilesPointer, gGraphicsTilesStateFlagSlot2, gTileSourceX, gTileSourceY,
                                        gTileDestinationX, gTileDestinationY, gTileDrawHeight, gTileDrawWidth})
                        mix(scratch);
                }
            }
        }
        // Cumulative framebuffer and scratch-state signatures from the original x86 routine.
        if (hash != test.signature) {
            std::fprintf(stderr, "%u-bit rasterizer opcode %02x signature: got %08x, expected %08x\n", test.bpp,
                         test.color >> 24, hash, test.signature);
            correct = false;
        }
    }
    return correct;
}

void rasterize_alpha_rect(int, int, unsigned int, int, int, unsigned int);

bool test_solid_rasterizer() {
    gGraphicsRenderMode = 1;
    gGraphicsViewportWidth = 5;
    gGraphicsTilePixelSize = 1;
    gGraphicsViewportHeight = 4;
    for (int y = 0; y < 5; ++y)
        std::fill_n(vram.data() + y * vram_pitch, 6, 0x03e0);
    draw_text_background_box(0, 0, 4, 3, 0x7c00, 2);
    draw_text_background_box(4, 3, 2, 2, 0x4210, 0);
    rasterize_alpha_rect(-1, 3, 4, 2, 0x7c00, 77);
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 6; ++x) {
            int expected = 0x03e0;
            if (y == 3 && x == 4)
                expected = 0x4210;
            else if (y == 3 && x >= 1 && x <= 2)
                expected = 0x26c0;
            else if (y >= 1 && y <= 2 && x >= 1 && x <= 3)
                expected = 0x3de0;
            if (vram[y * vram_pitch + x] != expected) {
                std::fprintf(stderr, "recovered solid rasterizer pixel (%d, %d) differs\n", x, y);
                return false;
            }
        }
    }
    return true;
}

#endif

bool test_player_boundary_contact() {
    int map[0x2c / sizeof(int) + 1]{};
    map[1] = map[2] = 256 << 16;
    map[3] = map[4] = 1;
    alignas(int) unsigned short block[4 + 8 * 8]{};
    block[4 + 2 * 8 + 1] = 1 << 5;
    map[0x2c / sizeof(int)] = 0x200001;
    alignas(int) unsigned short empty_tile[8]{}, boundary_tile[8]{};
    boundary_tile[3] = 0x50;
    unsigned char *sectors[]{reinterpret_cast<unsigned char *>(empty_tile),
                             reinterpret_cast<unsigned char *>(boundary_tile),
                             reinterpret_cast<unsigned char *>(block)};
    const unsigned char row_links[]{1, 0, 0, 0, 1, 0, 0x10, 0};
    gex::LevelState level{};
    level.map = reinterpret_cast<unsigned char *>(map);
    level.sectors = sectors;
    level.block_row_links = row_links;
    GXObject player{}, other{};
    player.gob_xpos = other.gob_xpos = 38 << 16;
    player.gob_ypos = other.gob_ypos = 72 << 16;

    const auto old_level = gBlockAnims;
    const auto old_frame = gGameFrameCounter;
    const auto old_boundary_frame = gPlayerBoundaryUpdateFrame;
    const auto old_boundary_object = gPlayerBoundaryObject;
    gBlockAnims = &level;
    gGameFrameCounter = 0x3111;

    player.gob_flags2 = 0x200;
    const bool previous = player_update_boundary_contact_and_get_previous(&player) == 1 && player.gob_flags2 == 0x300;
    player.gob_flags2 = 0;
    const bool once = !player_update_boundary_contact_and_get_previous(&player) && !player.gob_flags2;
    ++gGameFrameCounter;
    const bool next_frame = !player_update_boundary_contact_and_get_previous(&player) && player.gob_flags2 == 0x100;
    const bool other_object = !player_update_boundary_contact_and_get_previous(&other) && other.gob_flags2 == 0x100;

    gBlockAnims = old_level;
    gGameFrameCounter = old_frame;
    gPlayerBoundaryUpdateFrame = old_boundary_frame;
    gPlayerBoundaryObject = old_boundary_object;
    if (!previous || !once || !next_frame || !other_object)
        std::fputs("recovered boundary contact was not cached by object and frame\n", stderr);
    return previous && once && next_frame && other_object;
}

bool test_presentation_control() {
    constexpr int start = 8 * vram_pitch;
    constexpr int backdrop = 248 * vram_pitch;
    constexpr int end = 223 * vram_pitch + 319;
    vram[start] = 0x7fff;
    vram[backdrop] = 0x001f;
    vram[backdrop + end] = 0x7c00;
    vram[start + end + 1] = 0x4210;
    gGraphicsRedrawRequested = 2;
    gGraphicsFlushSuppressed = 1;
    graphics_request_redraw(1);
    if (vram[start] != 0x7fff || gGraphicsFlushCount != 0) {
        std::fputs("blocked presentation changed the transition buffer\n", stderr);
        return false;
    }

    gGraphicsFlushSuppressed = 0;
    gTileRendererUnknownMode = 3;
    gGraphicsGraphicsFrameViewportInitializationStateFlag = 1;
    graphics_request_redraw(1);
    const bool ok = vram[start] == 0x001f && vram[start + end] == 0x7c00 && vram[start + end + 1] == 0x4210 &&
                    gGraphicsFlushCount == 1 && gGraphicsFrameRedrawPending == 1 && gTileRendererUnknownMode == -1 &&
                    gGraphicsGraphicsFrameViewportInitializationStateFlag == 0 && gGraphicsActiveBufferIndex == 0;
    gGraphicsRedrawRequested = 0;
    if (!ok)
        std::fputs("recovered transition presentation or palette reset differs\n", stderr);
    return ok;
}

bool test_tile_animation_table() {
    alignas(int) unsigned char sector[88]{}, track_storage[42]{};
    auto *track = track_storage + 2;
    constexpr unsigned tile_index = 5;
    gex::write_archive_word(track, 3);
    gex::write_archive_word(track + 4, tile_index);
    gex::write_archive_word(track + 12, 1);
    gex::write_archive_word(track + 16, 0x10000);
    auto *frames = sector + 2;
    gex::write_archive_word(frames, 65);
    gex::write_archive_word(frames + 4, 73);
    gex::write_archive_word(frames + 8, 22);
    gex::write_archive_word(frames + 12, 67);
    gex::write_archive_word(frames + 16, 81);
    gex::write_archive_word(frames + 20, 32);

    unsigned char *sectors[]{sector};
    gex::LevelState level{};
    level.sectors = sectors;
    level.tiles = gLevelTerrainTiles;
    auto &tile = level.tiles[tile_index];
    auto *&group = gLevelTerrainAnimationDataPointers[gex::terrain_animation_groups - 1];
    group = track;
    M1_ProcessTileAnims(&level);
    const bool advanced = tile.asset == sector + 66 && tile.data == sector + 84 && tile.flags == 32;
    M1_ProcessTileAnims(&level);
    const bool wrapped = tile.asset == sector + 64 && tile.data == sector + 76 && tile.flags == 22 &&
                         gex::archive_word(track) == 3 && gex::archive_word(frames + 12) == 67;
    group = nullptr;
    tile = {};
    if (!advanced || !wrapped)
        std::fputs("recovered tile animation missed the final slot\n", stderr);
    return advanced && wrapped;
}

static bool test_color_transition();

bool test_graphics_startup() {
    graphics_reset_draw_packet_pool();
    gfx_initialize_render_surfaces();
    vram[0] = 0x7fff;
    vram[240 * vram_pitch] = 0x7fff;
    vram[320] = 0x7fff;
    gfx_open_graphics(2);
    const bool opened = gGraphicsInitialized == 1;
    gfx_close_graphics();
    const bool closed = gGraphicsInitialized == 0 && vram[0] == 0 && vram[240 * vram_pitch] == 0 && vram[320] == 0x7fff;
    gGraphicsGfxStateFlag = 1;
    vram[239 * vram_pitch + 319] = 0x7fff;
    vram[240 * vram_pitch] = 0x7fff;
    graphics_clear_frame_and_reset_window_flag();
    struct Rotation {
        int angle, x, y;
    };
    const Rotation expected[] = {
        {0, 65536, 0},         {32, 46340, 46340},     {64, 0, 65536},        {128, -65536, 0},
        {192, 0, -65536},      {-32, 46340, -46340},   {-96, -46340, -46340}, {-224, 46340, 46340},
        {-288, 46340, -46340}, {-352, -46340, -46340}, {288, 46340, 46340},
    };
    bool rotations_ok = true;
    for (const auto &test : expected) {
        int x = 65536, y = 0;
        flashing_graphics_inner_two(&x, &y, test.angle * 65536);
        rotations_ok &= x == test.x && y == test.y;
    }
    if (!rotations_ok)
        std::fputs("recovered sprite rotation samples differ\n", stderr);
    struct Wave {
        int offset, value;
    };
    const Wave wave[] = {
        {-321, -65516}, {-257, -1608}, {-192, 65536}, {-128, 0},   {-65, -65516}, {0, 0},       {1, 1608},
        {63, 65516},    {64, 65536},   {65, 65516},   {127, 1608}, {128, 0},      {129, -1608}, {192, -65536},
        {193, -65516},  {255, -1608},  {256, 0},      {257, 1608}, {321, 65516},
    };
    const bool wave_ok = std::all_of(std::begin(wave), std::end(wave), [](const Wave &sample) {
        return math_sample_half_turn_wave_over_interval(1000, 1128, 1000 + sample.offset) == sample.value;
    });
    if (!wave_ok)
        std::fputs("recovered interval wave samples differ\n", stderr);
    const bool ok = rotations_ok && wave_ok && opened && closed && gGraphicsGfxStateFlag == 0 &&
                    vram[239 * vram_pitch + 319] == 0 && vram[240 * vram_pitch] == 0x7fff &&
                    gTileDrawArenaStart == gex::draw_packets && gTileDrawPacketCursor == gex::draw_packets &&
                    gTileDrawArenaEnd == gex::draw_packets + gex::draw_packet_words &&
                    gGraphicsActiveBufferIndex == 0 && gGraphicsDrawEnvironments[0][0x17] == 1 &&
                    gGraphicsDrawEnvironments[1][0x18] == 1;
    if (!ok)
        std::fputs("recovered graphics startup state differs\n", stderr);
    return ok && test_color_transition();
}

#ifdef GEX_HAS_MENU_GRAPHICS
extern "C" void game_over_close_tv_static_vertically();

bool test_game_over_transition() {
    gGraphicsRenderMode = 0;
    gGraphicsViewportWidth = 320;
    gGraphicsTilePixelSize = 8;
    gGraphicsViewportHeight = 232;
    graphics_reset_draw_packet_pool();
    DRAW_Init();
    gfx_initialize_render_surfaces();
    gfx_open_graphics(2);
    GXINP_InitPads();
    game_over_close_tv_static_vertically();

    constexpr int width = gex::VideoWindow::width;
    constexpr int center = width / 2;
    const auto pixel = [](int x, int y) { return vram[y * vram_pitch + x] & 0x7fff; };
    const auto border = pixel(0, 64);
    const bool closed =
        border != 0 && pixel(width - 1, 64) == border && pixel(0, 175) == border && pixel(width - 1, 175) == border;
    bool static_visible = false;
    for (int y = 116; y < 124; ++y)
        static_visible |= pixel(center, y) != border;
    draw_cache_clear(1);
    gfx_close_graphics();
    if (!closed || !static_visible)
        std::fputs("recovered game-over transition did not close the TV borders over static\n", stderr);
    return closed && static_visible;
}
#endif

static bool test_sprite_modulation() {
    const unsigned int packed = gGraphicsGraphicsResolveSpriteModulationColorStateFlag;
    const unsigned char red = gPaletteFadeInitialBlue;
    gGraphicsGraphicsResolveSpriteModulationColorStateFlag = 0x808080;
    const bool neutral = graphics_resolve_sprite_modulation_color(0x900) == 0xc0c0c0;
    gGraphicsGraphicsResolveSpriteModulationColorStateFlag = 0x808040;
    gPaletteFadeInitialBlue = 0x40;
    const bool tinted = graphics_resolve_sprite_modulation_color(0x900) == 0xc0c060 &&
                        graphics_resolve_sprite_modulation_color(0x80c0) == 0x808040 &&
                        graphics_resolve_sprite_modulation_color(0x8000) == 0x404020;
    gGraphicsGraphicsResolveSpriteModulationColorStateFlag = packed;
    gPaletteFadeInitialBlue = red;
    return neutral && tinted;
}

static bool test_color_transition() {
    graphics_reset_neutral_modulation();
    GFX_Fade(4, 64, 64, 128, 128, 192, 192);
    constexpr unsigned int expected[] = {0x908070, 0xa08060, 0xb08050, 0xc08040};
    bool ok = true;
    for (const auto packed : expected) {
        graphics_step_color_transition();
        ok &= gGraphicsGraphicsResolveSpriteModulationColorStateFlag == packed && gObjectPalWaitFadeStateFlag == 1;
    }
    graphics_step_color_transition();
    ok &= gGraphicsGraphicsResolveSpriteModulationColorStateFlag == expected[3] && gObjectPalWaitFadeStateFlag == 0;
    graphics_reset_neutral_modulation();
    if (!ok)
        std::fputs("recovered transition differs from the original RGB modulation sequence\n", stderr);
    return ok;
}

static bool test_pause_and_resume() {
    GXObject player{};
    player.gob_flags = 0x1234;
    player.gob_xpos = 30 << 16;
    const GXObject before = player;
    const auto old_count = gGameWorldFreezeCount;
    const auto old_pause = gLevelPlayerFaceSupportTransitionsStateFlag;
    gGameWorldFreezeCount = 1;
    gLevelPlayerFaceSupportTransitionsStateFlag = 1;
    const auto *start = gTileDrawPacketCursor;
    ProcessPaused(reinterpret_cast<int *>(&player));
    const bool paused = !gPlayerPauseInputEdgeConsumed && !gPlayerPauseInputReleaseSeen &&
                        gGamePauseEffectSpawnTimer == 0x1517 && gPlayerPauseEffectFrameIndex == 0 &&
                        gPlayerPauseEffectSpawnIndex == 0 && gTileDrawPacketCursor > start &&
                        gGraphicsTxtStateFlagSlot2 == 110;

    auto *input = reinterpret_cast<unsigned char *>(&gInputControllers);
    input[0x19] = 1;
    ProcessPaused(reinterpret_cast<int *>(&player));
    const bool resumed = gPlayerPauseInputEdgeConsumed == 1 && !gPlayerPauseInputReleaseSeen &&
                         !gLevelPlayerFaceSupportTransitionsStateFlag && !input[0x19] &&
                         !gGameWorldFreezeCount && std::memcmp(&before, &player, sizeof(player)) == 0;
    gGameWorldFreezeCount = old_count;
    gLevelPlayerFaceSupportTransitionsStateFlag = old_pause;
    if (!paused || !resumed)
        std::fputs("recovered pause did not draw the retail label or resume on Start\n", stderr);
    return paused && resumed;
}

bool test_startup_font(void *idl) {
    graphics_reset_draw_packet_pool();
    DRAW_Init();
    gfx_initialize_render_surfaces();
    int font[5]{};
    TXT_LoadFont(font, idl, 1);
    std::uint32_t hash = 2166136261u;
    for (int y = 384; y < 480; ++y) {
        for (int x = 1008; x < 1022; ++x)
            hash = (hash ^ vram[y * vram_pitch + x]) * 16777619u;
    }
    const bool ok = gGraphicsTxtStateFlag == font && hash == 0xba8d8f82u && test_sprite_modulation();
    bool formatted = false;
    if (ok) {
        char literal[] = "GEX12";
        TXT_DrawPrintP(30 << 16, 40 << 16, literal, 0);
        const int expected_end = gGraphicsTxtCounter;
        const auto *before = gTileDrawPacketCursor;
        TXT_DrawPrintFP(30 << 16, 40 << 16, "%s%d", "GEX", 12);
        formatted = expected_end > 30 && gGraphicsTxtCounter == expected_end && gGraphicsTxtStateFlagSlot2 == 40 &&
                    gTileDrawPacketCursor - before == (24 + 5 * 40) / sizeof(*before);
        GXObject floating_score{};
        char extra_life[] = "3UP";
        floating_score.gob_xpos = 100 << 16;
        floating_score.gob_ypos = 50 << 16;
        floating_score.gob_work0 = -3;
        floating_score.gob_work2 = 21;
        before = gTileDrawPacketCursor;
        floating_score_text_draw(reinterpret_cast<int *>(&floating_score));
        formatted &= floating_score.gob_work1 == TXT_PixelLength(extra_life) >> 2 && floating_score.gob_work2 == 22 &&
                     floating_score.gob_work3 == 2 && !gObjectFloatingScoreTextMotionAnchor &&
                     gTileDrawPacketCursor - before == (24 + 3 * 40) / sizeof(*before);
    }
    const bool paused = formatted && test_pause_and_resume();
    draw_cache_clear(1);
    TXT_UnloadFont(font);
    gGraphicsTxtStateFlag = nullptr;
    if (!ok)
        std::fprintf(stderr, "recovered startup font atlas signature: %08x\n", hash);
    if (ok && !formatted)
        std::fputs("recovered formatted font packets differ from literal text\n", stderr);
    return ok && formatted && paused;
}

bool test_startup_global_objects() {
    BLOC_OpenBlockSupport();
    const auto available = nblocksFree;
    LoadGex();
    BLOC_BlockLoader();
    const bool ready = gArchiveCurrentObjectLoadBuffer && pGlobOffset && GX_Resolve() && gScriptCurrentGlob &&
                       !gNumReadRequests && nblocksFree == available - 64;
    level_release_loaded_data_blocks();
    const bool released =
        !gScriptCurrentGlob && !gArchiveCurrentObjectLoadBuffer && !pGlobOffset && nblocksFree == available;
    BLOC_CloseBlockSupport();
    if (ready && released)
        return true;
    std::fputs("recovered global object archive did not resolve and release\n", stderr);
    return false;
}

#if defined(GEX_HAS_LEVEL_SELECTOR) && defined(GEX_HAS_MENU_GRAPHICS)
extern "C" {
void DoLevelSelectScreen();
extern int gLevelSelectScreenIndex, gLevelMapVisibleLevelCount, gGameLevelFlowState;
extern volatile int gGameMainLoopState;
}

bool test_level_selector_screen(void *idl) {
    class SelectorWindow final : public gex::VideoWindow {
      public:
        bool present(gex::FrameView frame) override {
            for (int y = 0; y < height; ++y)
                drew |= std::any_of(frame.pixels + y * frame.pitch, frame.pixels + y * frame.pitch + width,
                                    [](auto pixel) { return pixel & 0x7fff; });
            if (drew)
                keyboard().key('X', true);
            return true;
        }
        bool pump() override {
            return ++polls < 16;
        }

        bool drew = false;
        int polls = 0;
    } window;

    graphics_reset_draw_packet_pool();
    DRAW_Init();
    gfx_initialize_render_surfaces();
    int font[5]{};
    TXT_LoadFont(font, idl, 1);
    BLOC_OpenBlockSupport();
    const auto available = nblocksFree;
    gex::bind_video_window(&window);
    GXINP_InitPads();
    window.keyboard().focus(true);
    gLevelSelectScreenIndex = 1;
    gLevelMapVisibleLevelCount = 0;
    DoLevelSelectScreen();
    gex::bind_video_window(nullptr);
    const bool selected = window.drew && gGameLevelFlowState == 2 && gCurrentLevelIndex == 28 && !gGameMainLoopState &&
                          nblocksFree == available - 64;

    draw_cache_clear(1);
    level_release_loaded_data_blocks();
    const bool released = nblocksFree == available;
    BLOC_CloseBlockSupport();
    TXT_UnloadFont(font);
    gGraphicsTxtStateFlag = nullptr;
    if (!selected || !released)
        std::fprintf(stderr, "recovered selector: drew=%d state=%d level=%d close=%d released=%d\n", window.drew,
                     gGameLevelFlowState, gCurrentLevelIndex, int(gGameMainLoopState), released);
    return selected && released;
}
#endif

static bool test_palette_uploads(const void *head, const void *tail, bool submitted) {
    int changed = 0;
    for (int i = 0; head && i < palette_cache_4bpp_slot_count + palette_cache_8bpp_slot_count; ++i) {
        const auto upload = read_vram_upload(head);
        if (!upload.pixels)
            return false;
        const auto &rect = upload.rect;
        if (rect.y < 480 || rect.y >= vram_height || rect.h != 1 ||
            (rect.w == 16 ? rect.x < 320 || rect.x >= 512 || rect.x % 16 != 0
                          : rect.w != 256 || (rect.x != 512 && rect.x != 768)))
            return false;
        const auto *dest = vram.data() + rect.y * vram_pitch + rect.x;
        const bool same = std::memcmp(upload.pixels, dest, rect.w * sizeof(*dest)) == 0;
        changed += !same;
        if (submitted && !same)
            return false;
        if (head == tail)
            return !upload.next && (submitted || changed > 0);
        head = upload.next;
    }
    return false;
}

static bool test_terrain_raster(int head, int *tail, int current, bool expect_uploads) {
    unsigned sprites = 0, modes = 0;
    bool reached_tail = false;
    for (auto *packet = tile_packet_at(head); packet; packet = tile_packet_at(packet[0])) {
        const auto command = static_cast<unsigned>(packet[1]);
        // This retail sample uses only opaque 4-bit textures.
        if (command >> 24 == 0xe1 && !(command & 0x180)) {
            if (++modes > 9)
                return false;
        } else if (command >> 24 == 0x64 && modes && gTileDrawPacketCursor - packet >= 5) {
            if (++sprites > 26)
                return false;
        } else {
            return false;
        }
        if (packet == tail) {
            reached_tail = true;
            break;
        }
    }
    if (!reached_tail || sprites != 26 || modes != 9)
        return false;

    gGraphicsRenderMode = 0;
    gGraphicsViewportWidth = 320;
    gGraphicsTilePixelSize = 8;
    gGraphicsViewportHeight = 232;
    gGraphicsFramebufferWidth = 320;
    gGraphicsFramebufferHeight = 224;
    for (int y = 0; y < 240; ++y)
        std::fill_n(vram.data() + y * vram_pitch, 320, 0);
    const auto *palette_head = first_vram_upload();
    const auto *palette_tail = last_vram_upload();
    if (expect_uploads ? !test_palette_uploads(palette_head, palette_tail, false) : palette_head != nullptr)
        return false;
    graphics_request_redraw(0);
    CEL_DrawCels(1);
    const int next = current ^ 1;
    if ((expect_uploads && !test_palette_uploads(palette_head, palette_tail, true)) || first_vram_upload() ||
        last_vram_upload() || gCelDrawBufferIndex != next ||
        gGraphicsCelDrawBufferPointer != &gCelDrawBuffers[current] ||
        gGraphicsGraphicsQueueSpriteDrawPacketsTable != &gCelDrawBuffers[next])
        return false;

    std::uint32_t hash = 2166136261u;
    int drawn = 0;
    for (int y = 0; y < 240; ++y) {
        for (int x = 0; x < 320; ++x) {
            const auto pixel = vram[y * vram_pitch + x];
            drawn += pixel != 0;
            hash = (hash ^ pixel) * 16777619u;
        }
    }
    constexpr std::uint32_t retail_signature = 0xb0d3c144u;
    if (drawn != 15634 || hash != retail_signature) {
        std::fprintf(stderr, "retail terrain wrote %d pixels with signature %08x\n", drawn, hash);
        return false;
    }
    graphics_request_redraw(1);
    return gGraphicsActiveBufferIndex == static_cast<unsigned>(next);
}

static bool test_terrain_packets(const gex::LevelState *level, int current) {
    graphics_reset_draw_packet_pool();
    RM_DrawTiles(level, gCameraXPosition, gCameraYPosition);

    constexpr int list_end = 0xffffff;
    const auto count = [=](int head, const int *tail) {
        unsigned sprites = 0;
        for (unsigned i = 0; i < 2048; ++i) {
            if (head == list_end)
                return sprites;
            const auto *packet = tile_packet_at(head);
            if (!packet)
                return 0u;
            const unsigned opcode = static_cast<unsigned>(packet[1]) >> 24;
            if (opcode == 0x64 || opcode == 0x66 || opcode == 0x2c || opcode == 0x2e)
                ++sprites;
            else if (opcode != 0xe1)
                return 0u;
            if (packet == tail)
                return sprites;
            head = packet[0];
        }
        return 0u;
    };
    if (count(gDraw4Ptr, gDraw4Data) == 0)
        return false;
    if (gGraphicsGraphicsQueueSpriteDrawPacketsTable != &gCelDrawBuffers[current] ||
        gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag != 0)
        return false;
    const int initial_draw4 = gCelDrawBuffers[current];
    RM_LinkLoPriCels();
    const bool empty4 = gDraw4Ptr == list_end;
    const auto *low4 = gGraphicsGraphicsQueueSpriteDrawPacketsTable;
    if (gCelDrawBuffers[current] != (empty4 ? initial_draw4 : gDraw4Ptr) ||
        low4 != (empty4 ? &gCelDrawBuffers[current] : gDraw4Data) ||
        gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag != 0xffff)
        return false;

    gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag = 0;
    RM_LinkHiPriCels();
    const auto linked = [=](int high, const int *high_tail, const int *low_tail, const int *tail) {
        return high == list_end ? tail == low_tail : *low_tail == high && tail == high_tail;
    };
    const bool ok = gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag == 0xffff &&
                    linked(gDrawunk4Ptr, gDrawunk4Data, low4, gGraphicsGraphicsQueueSpriteDrawPacketsTable);
    return ok && !empty4 &&
           test_terrain_raster(gCelDrawBuffers[current], gGraphicsGraphicsQueueSpriteDrawPacketsTable, current,
                               current == 0);
}

static bool test_terrain_camera(gex::LevelState *level) {
    gBlockAnims = level;
    gCameraXPosition = 1 << 16;
    gCameraYPosition = 700 << 16;
    gCameraScrollDeltaX = -(2 << 16);
    gLevelCameraStateFlag = 4 << 16;
    camera_apply_scroll_and_clamp();
    const bool drawn = gCameraXPosition == 0 && gCameraYPosition == (704 << 16) && test_terrain_packets(level, 0) &&
                       test_terrain_packets(level, 1);
    camera_restore_scroll_origin();
    const bool restored = gCameraXPosition == (1 << 16) && gCameraYPosition == (700 << 16) &&
                          gCameraScrollDeltaX == 0 && gLevelCameraStateFlag == 0;
    gBlockAnims = nullptr;
    gCameraXPosition = 0;
    gCameraYPosition = 0;
    return drawn && restored;
}

static bool test_retail_hud(const gex::LevelState &level) {
    const auto *groups = gLevelMapGroups;
    for (auto *slot = gex::intro_group_links(level); gex::archive_word(slot); slot += 4) {
        const auto *list = gex::resolve_intro_group(level, slot);
        const auto *intro = list + 4;
        for (unsigned int i = 0, count = gex::archive_word(list); i < count; ++i, intro += 16) {
            if ((gex::archive_word(intro + 4) & 0x3fff) != 214)
                continue;
            const auto flags = gex::archive_word(intro + 8);
            const auto group = flags & 0xffff;
            const auto priority = ((flags >> 24) & 15) + 1;
            if (group != 34 || priority >= 9 || !groups || !groups[group - 1].glob)
                return false;
            GXObject hud{};
            hud.gob_type = 214;
            hud.set_load_data(groups[group - 1].glob);
            hud.gob_flags = static_cast<uint32_t>(priority);
            InitPlayer();
            LST_Init(&gLevelObjectLists[priority]);
            LST_Init(&gLevelObjectLists[9]);
            LST_AddTail(&gLevelObjectLists[priority], &hud);
            object_214_init(&hud, 0);
            const bool initialized = gObject214ActiveInstance == &hud &&
                                     gex::list_pointer(&gLevelObjectLists[9], 0) == &hud && (hud.gob_flags & 15) == 9;
            graphics_reset_draw_packet_pool();
            DRAW_Init();
            const auto *before = gTileDrawPacketCursor;
            if (initialized)
                HUDDraw(&hud);
            const bool drew =
                gTileDrawPacketCursor > before && gGraphicsGraphicsQueueSpriteDrawPacketsTable != gCelDrawBuffers;
            std::array<std::uint16_t, 320 * 224> terrain;
            for (int y = 8; y < 232; ++y)
                std::copy_n(vram.data() + y * vram_pitch, 320, terrain.data() + (y - 8) * 320);
            graphics_request_redraw(0);
            CEL_DrawCels(1);
            bool rasterized = false;
            for (int y = 8; y < 232; ++y) {
                auto *row = vram.data() + y * vram_pitch;
                const auto *saved = terrain.data() + (y - 8) * 320;
                rasterized |= !std::equal(row, row + 320, saved);
                std::copy_n(saved, 320, row);
            }
            draw_cache_clear(1);
            LST_Remove(&hud);
            gObject214ActiveInstance = 0;
            return initialized && drew && rasterized;
        }
    }
    return false;
}

bool test_map_resources(void *directory) {
    graphics_reset_draw_packet_pool();
    DRAW_Init();
    gfx_initialize_render_surfaces();
    BLOC_OpenBlockSupport();
    const auto available = nblocksFree;
    unsigned char **texture_table = nullptr;
    unsigned char *texture_root = nullptr;
    const auto load = [&](int section) {
        if (!M1_OpenLevelFile(static_cast<gex::ArchiveDirectory *>(directory), section, &texture_table, &texture_root))
            return false;
        BLOC_BlockLoader();
        return texture_table && texture_root && !gNumReadRequests;
    };
    const auto upload = [&](void (*loader)(void *, unsigned int)) {
        const auto root_link = gex::archive_word(texture_root);
        auto *slot = LINK_RESOLVE(texture_table, root_link);
        if (!gex::archive_word(slot))
            slot += 4;
        const auto list_link = gex::archive_word(slot);
        const auto *list = LINK_RESOLVE(texture_table, list_link);
        const auto cell_link = gex::archive_word(list);
        loader(texture_table, root_link);
        return list_link && gex::archive_word(slot) == list_link && gex::archive_word(list) == cell_link;
    };

    bool ok = load(2);
    if (ok) {
        ok = upload(rm_load_textures) && gGraphicsRmTextureCacheEntries == rm_texture_cache_entries &&
             nblocksFree == available && vram[320] == 0x3444 && vram[321] == 0x8443 &&
             rm_texture_cache_entries[422].pos.x == 0;
    }

    if (ok && load(3)) {
        ok = upload(gob_load_textures) && gGobTextureCacheEntries == gob_texture_cache_cursor &&
             nblocksFree == available && gob_texture_cache_cursor[118].pos.x != 0 &&
             gob_texture_cache_cursor[119].pos.x == 0;
    } else {
        ok = false;
    }

    auto *const level = gMainLevelState;
    const auto *const alternate = gTransitionLevelState;
    const auto empty = [](const gex::LevelState &state) {
        return !state.directory && !state.map && !state.sectors && !state.contour_links && !state.block_row_links &&
               !state.block_animations && !state.tiles && !state.reserved_10 && !state.reserved_18;
    };
    ok = ok && empty(*alternate);
    if (ok) {
        gCurrentLevelIndex = 16;
        M1_IsLoadingMapLevel = 1;
        m1_load_level(static_cast<gex::ArchiveDirectory *>(directory), level, 4);
        M1_IsLoadingMapLevel = 0;
        BLOC_BlockLoader();
        ok = level->directory == directory && level->map && level->sectors && level->tiles == gLevelTerrainTiles &&
             gLevelStreamLoadStage == 4 && gLevelStreamingLevelIndex == 16 && !gNumReadRequests;
    }
    if (ok) {
        const auto *packed_map = LINK_RESOLVE(level->sectors, gex::archive_word(level->map));
        const auto intro_link = gex::archive_word(packed_map + 0x24);
        const auto *intro_slots = LINK_RESOLVE(level->sectors, intro_link);
        const auto first_intro = gex::archive_word(intro_slots);
        const auto *pair = LINK_RESOLVE(level->sectors, gex::archive_word(packed_map + 0x18));
        const auto *rows = LINK_RESOLVE(level->sectors, gex::archive_word(pair));
        const auto *animations = LINK_RESOLVE(level->sectors, gex::archive_word(pair + 4));
        const auto first_row = gex::archive_word(rows);
        const auto first_animation = gex::archive_word(animations);
        const auto *grid = packed_map + 0x2c;
        const auto *grid_end = grid + 4 * gex::archive_word(packed_map + 0xc) * gex::archive_word(packed_map + 0x10);
        while (grid != grid_end && !gex::archive_word(grid))
            grid += 4;
        const auto first_grid = grid == grid_end ? 0u : gex::archive_word(grid);
        const auto *first_cell = first_grid ? LINK_RESOLVE(level->sectors, first_grid) : nullptr;
        const auto cell_link = first_cell ? gex::archive_word(first_cell + 4) : 0u;
        M1_ResolveMap(level);
        const auto *map = reinterpret_cast<const int *>(level->map);
        unsigned tile_words = 0;
        for (const auto &tile : gLevelTerrainTiles)
            tile_words += (tile.asset != nullptr) + (tile.data != nullptr) + (tile.flags != 0);
        ok = map[1] == (12240 << 16) && map[2] == (1200 << 16) && map[3] == 48 && map[4] == 5 && first_intro &&
             gex::archive_word(level->map + 0x24) == intro_link && gex::intro_group_links(*level) == intro_slots &&
             level->block_row_links == rows && first_row && gex::archive_word(rows) == first_row &&
             level->block_animations == animations && gex::archive_word(animations) == first_animation && first_cell &&
             gex::archive_word(grid) == first_grid && gex::archive_word(first_cell + 4) == cell_link &&
             gex::archive_word(intro_slots) == first_intro && gLevelMapGroups && tile_words > 422 &&
             rm_texture_cache_slot_count == 422 && test_terrain_camera(level);
        if (ok && !test_retail_hud(*level)) {
            std::fputs("recovered HUD initialization or rasterization failed\n", stderr);
            ok = false;
        }
    }
    if (level->sectors)
        M1_UnloadLevel(level);
    ok = ok && nblocksFree == available && empty(*level) && empty(*alternate);
    BLOC_CloseBlockSupport();
    if (!ok)
        std::fputs("recovered texture or map resource integration failed\n", stderr);
    return ok;
}
