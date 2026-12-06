#include "gex/game/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/level_directory.h"
#include "gex/engine/archive_file.h"
#include "gex/game/retail_data.h"
#include "gex/game/level_state.h"
#include "gex/engine/block_requests.h"
#include "gex/game/level_api.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/script_api.h"
#include "gex/game/string_resources.h"

// --- level_clear_breakable_help_and_bubble_resources ---
extern "C" {

extern "C" void level_clear_breakable_help_and_bubble_resources() {
    for (auto &resource : gPlayerLevelResourcePointers)
        resource = nullptr;
    for (auto &resource : gPlayerEffectResourcePointers)
        resource = nullptr;
    gSplashGlob = 0;
    gPlayerBubbleGlob = 0;
}
}

// --- level_directory ---
namespace {
using Directory = gex::ArchiveDirectory;

constexpr unsigned entry_count = (0x457c38 - 0x4577b0) / 8;
constexpr unsigned sequence_size = 0x455cae - 0x455c67;
Directory level_directory{}, extra_directory{};
} // namespace

extern "C" {
Directory *gLevelDir = &level_directory;
Directory *gIDLDir = &extra_directory;
int gLevelSecondaryFileLoaded, gLevelFileLoaded;
LevelEntry gLevelEntryMetadataTable[entry_count];
std::uint8_t gDemoLevelSequence[sequence_size];
}

namespace {
void apply_retail_level_data(const std::array<std::uint8_t, entry_count * 8> &bytes) {
    for (unsigned i = 0; i < entry_count; ++i) {
        const auto *entry = bytes.data() + i * 8;
        gLevelEntryMetadataTable[i] = {
            static_cast<std::uint16_t>(entry[0] | (entry[1] << 8)),
            {entry[2], entry[3], entry[4], entry[5], entry[6], entry[7]},
        };
    }
}

void apply_retail_demo_sequence(const std::array<std::uint8_t, sequence_size> &bytes) {
    for (unsigned i = 0; i < sequence_size; ++i)
        gDemoLevelSequence[i] = bytes[i];
}
} // namespace

bool gex::load_retail_level_data(const char *path) {
    std::array<std::uint8_t, entry_count * 8> bytes;
    if (!read_retail_table(path, bytes, 0xf009af55u))
        return false;
    apply_retail_level_data(bytes);
    return true;
}

bool gex::load_retail_level_data_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name) {
    std::array<std::uint8_t, entry_count * 8> bytes;
    if (!data || size != bytes.size()) {
        std::fprintf(stderr, "%s: expected %zu bytes of level directory data, got %zu\n", source_name, bytes.size(),
                     size);
        return false;
    }
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = data[i];
    if (!verify_retail_table(source_name, bytes, 0xf009af55u))
        return false;
    apply_retail_level_data(bytes);
    return true;
}

bool gex::load_retail_demo_sequence(const char *path) {
    std::array<std::uint8_t, sequence_size> bytes;
    if (!read_retail_table(path, bytes, 0x05762ab2u))
        return false;
    apply_retail_demo_sequence(bytes);
    return true;
}

bool gex::load_retail_demo_sequence_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name) {
    std::array<std::uint8_t, sequence_size> bytes;
    if (!data || size != bytes.size()) {
        std::fprintf(stderr, "%s: expected %zu bytes of demo sequence data, got %zu\n", source_name, bytes.size(),
                     size);
        return false;
    }
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = data[i];
    if (!verify_retail_table(source_name, bytes, 0x05762ab2u))
        return false;
    apply_retail_demo_sequence(bytes);
    return true;
}

// --- level_enter_noop_hook ---
extern "C" {
extern "C" void level_enter_noop_hook() {}
}

// --- level_load_if_unloaded ---
extern "C" {

extern char kStrLevelRuntimeLoadLevelLd[];

void draw_cache_clear(int all);
void graphics_prepare_background_packets(int all);
void M1_OpenLevelDirs(void);

void level_load_if_unloaded(void) {
    if (gLevelLoadedLevelIndex < 0) {
        draw_cache_clear(1);
        graphics_prepare_background_packets(1);
        PAR_ClearParallaxs();
        gLevelTileDrawingEnabled = 0;
        gLevelLoadedLevelIndex = gCurrentLevelIndex;
        M1_OpenLevelDirs();
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrLevelRuntimeLoadLevelLd), gCurrentLevelIndex);
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrArchiveStartupAssetsFreeBlocks), nblocksFree);
        m1_load_level(gLevelDir, gMainLevelState, 4);
    }
}
}

// --- level_prepare_transition_backdrop ---
extern "C" {

void graphics_request_transition_backdrop(void);
void graphics_generate_tv_static(void);
void graphics_prepare_background_packets(int);
void level_prepare_transition_backdrop(void) {
    if (!gLevelPlayerFaceSupportTransitionsStateFlag) {
        if (gLevelMainStateFlag != 1)
            graphics_prepare_background_packets(gLevelLevelStateFlag);
        else {
            graphics_generate_tv_static();
            graphics_prepare_background_packets(gLevelLevelStateFlag);
        }
    } else
        graphics_request_transition_backdrop();
}
}

// --- level_release_loaded_data_blocks ---
extern "C" {

extern "C" void level_release_loaded_data_blocks() {
    if (gScriptCurrentGlob != 0) {
        BLOC_FreeBlocks(gArchiveCurrentObjectLoadBuffer);
        gArchiveCurrentObjectLoadBuffer = nullptr;
        gScriptCurrentGlob = 0;
        pGlobOffset = nullptr;
    }
}
}

// --- level_run_main_loop ---
extern "C" {
extern void graphics_clear_frame_and_reset_window_flag(void);
extern void M1_ExitLevel(void *);
void level_run_main_loop(void) {
    gLevelObjectIntroRadius = 0xa00000;
    gLevelObjectIntroRemovalRadius = 0xc00000;
    M1_EnterLevel(gMainLevelState);
    graphics_clear_frame_and_reset_window_flag();
    while (M1_PlayLevel(gMainLevelState) && !gGameMainLoopState)
        ;
    M1_ExitLevel(gMainLevelState);
}
}
