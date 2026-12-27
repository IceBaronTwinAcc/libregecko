#include "gex/game/globals.h"
#include "gex/engine/archive_file.h"
#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/block_requests.h"
#include "gex/engine/terrain_tiles.h"
#include "gex/game/map_groups.h"
#include "gex/engine/script_images.h"
#include "gex/game/level_intros.h"

#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/string_resources.h"

#include <cstring>

// --- m1_close_level_dirs ---
extern "C" {

extern "C" void M1_CloseLevelDirs() {
    if (gLevelFileLoaded != 0) {
        CDIO_CloseDirectory(gIDLDir);
        gLevelFileLoaded = 0;
    }
    if (gLevelSecondaryFileLoaded != 0) {
        CDIO_CloseDirectory(gLevelDir);
        gLevelSecondaryFileLoaded = 0;
    }
}
}

// --- m1_ensure_level_loaded ---
extern "C" {

void gfx_initialize_backdrop(void);
}

extern "C" void M1_EnsureLevelLoaded(void) {
    int streamResult;
    if (gLevelTileDrawingEnabled == 0) {
        gLevelTileDrawingEnabled = 1;
        do {
            gfx_initialize_backdrop();
            streamResult = M1_StreamLevel(gMainLevelState);
        } while (streamResult == 0);
        M1_ResolveMap(gMainLevelState);
        TracePrintf_Debug(reinterpret_cast<const char *>(kStrArchiveStartupAssetsFreeBlocks), nblocksFree);
    }
}

// --- m1_game_loop ---
extern "C" {

extern unsigned char gDemoLevelSequence[];
extern char kStrLevelRuntimeLoadingLevel[];

void music_stop_unless_level_reuses_track(int);
void level_release_loaded_data_blocks(void);
void M1_FreeLevel(void);
void draw_cache_clear(int);
void M1_OpenLevelDirs(void);
void graphics_clear_frame_and_reset_window_flag(void);
void M1_ExitLevel(void *);
void GFX_FreeImageCache(void);
void FreeSFX(void);
void M1_GameLoop(void) {
    int levelSequenceIndex;
    gex::LevelState *level;
    unsigned int levelId;
    int operationResult;
    int zero;
    int levelDone;
    music_stop_unless_level_reuses_track(1);
    if ((gLevelRemoteCollectionFlags[0x1c] & 2) != 0 && (gLevelRemoteCollectionFlags[0x1d] & 2) != 0 &&
        (gLevelRemoteCollectionFlags[0x1e] & 2) != 0 && (gLevelRemoteCollectionFlags[0x1f] & 2) != 0 &&
        (gLevelRemoteCollectionFlags[0x3e] & 2) != 0 && (gLevelRemoteCollectionFlags[0x88] & 2) != 0 &&
        (gLevelRemoteCollectionFlags[0x89] & 2) != 0 && (gLevelRemoteCollectionFlags[0x8a] & 2) != 0)
        levelSequenceIndex = 0;
    else
        levelSequenceIndex = 0x44;
    level = gMainLevelState;
    zero = 0;
    levelDone = 0;
    level_release_loaded_data_blocks();
    M1_FreeLevel();
    gLevelExitRequested = 1;
    while (gGameMainLoopState == zero && levelDone == 0) {
        gCurrentLevelId = gCurrentLevelIndex;
        levelSequenceIndex++;
        levelId = gDemoLevelSequence[levelSequenceIndex];
        if (levelId == 0)
            break;
        draw_cache_clear(1);
        assert_fail(reinterpret_cast<const char *>(kStrLevelRuntimeLoadingLevel), levelId);
        gCurrentLevelIndex = levelId;
        M1_OpenLevelDirs();
        m1_load_level(gLevelDir, level, 1);
        do {
            operationResult = M1_StreamLevel(level);
        } while (operationResult == 0);
        M1_ResolveMap(level);
        M1_CloseLevelDirs();
        if (gCurrentLevelIndex == 0x45 || gCurrentLevelIndex == 0x86 || gCurrentLevelIndex == 0x8b) {
            gLevelObjectIntroRadius = 0x780000;
            gLevelObjectIntroRemovalRadius = 0x780000;
        } else {
            gLevelObjectIntroRemovalRadius = 0x3e80000;
            gLevelObjectIntroRadius = zero;
        }
        gGameLevelFlowState = 4;
        gLevelFlowControllerState = 6;
        M1_EnterLevel(level);
        gLevelTransitionRequested = 1;
        graphics_clear_frame_and_reset_window_flag();
        do {
            operationResult = M1_PlayLevel(level);
            levelDone = gLevelCompletionState;
            if (operationResult == 0 || reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 ||
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0 ||
                reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] != 0 || gGameMainLoopState != 0)
                break;
        } while (levelDone == 0);
        M1_ExitLevel(level);
        OBT_FreeObjectTextureMaps();
        GFX_FreeImageCache();
        FreeSFX();
        M1_UnloadLevel(level);
    }
    music_stop_unless_level_reuses_track(1);
    gLevelExitRequested = 0;
    gGameLevelFlowState = -1;
    gLevelFlowControllerState = 2;
}
}

// --- m1_get_block_attribute_id_at_pos ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

unsigned int M1_GetBlockAttributeIDAtPos(const gex::LevelState *level, int x, int y) {
    if (x < 0)
        return 1;
    if (y < 0)
        return 0;
    if (x >= gex::map_width(*level))
        return 1;
    if (y >= gex::map_height(*level))
        return 4;
    return gex::archive_half(check_wall_collision_inner(level, x, y) + 6);
}
}

// --- m1_get_contour_data_from_id ---
extern "C" int M1_GetContourDataFromID(const gex::LevelState *level, unsigned int contour, unsigned int x) {
    const auto index = contour & ~0xc000u;
    const auto link = gex::archive_word(level->contour_links + index * gex::retail_block_word_bytes);
    if (!link)
        return 0;
    const auto *samples = LINK_RESOLVE(level->sectors, link);
    const auto column = (x >> 16) & 31u;
    auto height = samples[(contour & 0x4000u) ? 31u - column : column];
    if (height && (contour & 0x8000u))
        height = static_cast<uint8_t>(33 - height);
    return height * 0x10000;
}

// --- m1_open_level_dirs ---
typedef struct LevelInfo {
    unsigned char unk0;
    unsigned char unk1;
    unsigned char fileIndex;  /* 0x2 */
    unsigned char extraIndex; /* 0x3 */
    int unk4;
} LevelInfo;
extern "C" {

void M1_OpenLevelDirs(void) {
    int extraDirectoryIndex;
    if (!gLevelSecondaryFileLoaded) {
        CDIO_OpenDirectory(gArchiveIdlDirectory, gLevelDir, gLevelEntryMetadataTable[gCurrentLevelIndex].rest[0]);
        gLevelSecondaryFileLoaded = 1;
    }
    if (!gLevelFileLoaded) {
        extraDirectoryIndex = gLevelEntryMetadataTable[gCurrentLevelIndex].rest[1];
        if (extraDirectoryIndex) {
            CDIO_OpenDirectory(gArchiveIdlDirectory, gIDLDir, extraDirectoryIndex);
            gLevelFileLoaded = 1;
        }
    }
}
}

// --- m1_process_block_anims ---
extern "C" void M1_ProcessBlockAnims(gex::LevelState *level) {
    for (auto *anim = level->block_animations; gex::archive_word(anim); anim += 20) {
        const auto elapsed = gex::archive_word(anim + 12) + gex::archive_word(anim + 16);
        if (static_cast<int32_t>(elapsed) <= 0x10000) {
            gex::write_archive_word(anim + 12, elapsed);
            continue;
        }

        auto *frames = LINK_RESOLVE(level->sectors, gex::archive_word(anim));
        auto index = gex::archive_word(anim + 8) + 1;
        const auto *frame = frames + index * 16;
        if (gex::archive_half(frame) == 0xffff) {
            index = 0;
            frame = frames;
        }
        gex::write_archive_word(anim + 12, elapsed - 0x10000);
        gex::write_archive_word(anim + 8, index);
        std::memcpy(gex::block_for_tile(*level, gex::archive_word(anim + 4)), frame, 16);
    }
}

// --- m1_resolve_map ---
namespace {
std::vector<gex::MapProperty> parse_property_list(unsigned char **base, uint32_t link) {
    std::vector<gex::MapProperty> props;
    const unsigned char *cursor = LINK_RESOLVE(base, link);
    if (!cursor)
        return props;
    while (const uint32_t code = gex::archive_word(cursor)) {
        const uint32_t raw_val = gex::archive_word(cursor + 4);
        gex::MapProperty prop{};
        prop.field_code = code;
        if ((code & 0x80000000u) != 0) {
            prop.ptr_value = LINK_RESOLVE(base, raw_val);
        } else {
            prop.int_value = static_cast<int32_t>(raw_val);
        }
        props.push_back(prop);
        cursor += 8;
    }
    return props;
}
} // namespace

extern "C" void M1_ResolveMap(gex::LevelState *level) {
    auto *base = level->sectors;
    if (base) {
        for (int i = 0; base[i]; ++i)
            gex::register_script_image(base[i], gex::retail_block_bytes);
    }

    auto *root = LINK_RESOLVE(base, gex::archive_word(level->map));
    level->map = root;

    delete level->resolved_map;
    auto *resolved = new gex::ResolvedMapData();
    level->resolved_map = resolved;

    std::size_t total_intros = 0;
    for (auto *slot = gex::intro_group_links(*level); gex::archive_word(slot); slot += 4) {
        const unsigned char *group = gex::resolve_intro_group(*level, slot);
        total_intros += gex::archive_word(group);
    }
    if (total_intros > 0)
        resolved->intro_properties.reserve(total_intros);

    for (auto *slot = gex::intro_group_links(*level); gex::archive_word(slot); slot += 4) {
        const unsigned char *group = gex::resolve_intro_group(*level, slot);
        const uint32_t count = gex::archive_word(group);
        const unsigned char *entry = group + 4;
        for (uint32_t i = 0; i < count; ++i, entry += 16) {
            resolved->intro_properties.emplace(entry, parse_property_list(base, gex::archive_word(entry + 12)));
        }
    }

    level->contour_links = LINK_RESOLVE(base, gex::archive_word(root + 0x1c));

    const auto *pair = LINK_RESOLVE(base, gex::archive_word(root + 0x18));
    level->block_row_links = LINK_RESOLVE(base, gex::archive_word(pair));
    level->block_animations = LINK_RESOLVE(base, gex::archive_word(pair + 4));

    gex::resolve_terrain_tiles(*level);

    const unsigned char *groups = LINK_RESOLVE(base, gex::archive_word(root + 0x20));
    while (const uint32_t group_link = gex::archive_word(groups)) {
        std::vector<gex::MapGroupEntry> group_entries;
        const unsigned char *objects = LINK_RESOLVE(base, group_link);
        while (const uint32_t obj_link = gex::archive_word(objects)) {
            gex::MapGroupEntry entry{};
            entry.glob = GOB_ResolveLoadObject(base, obj_link);
            entry.properties = parse_property_list(base, gex::archive_word(objects + 4));
            group_entries.push_back(std::move(entry));
            objects += 8;
        }
        resolved->groups.push_back(std::move(group_entries));
        groups += 4;
    }

    gLevelMapGroups =
        (!resolved->groups.empty() && !resolved->groups[0].empty()) ? resolved->groups[0].data() : nullptr;
}

// --- m1_unload_level ---
extern "C" {

extern "C" void M1_UnloadLevel(gex::LevelState *level) {
    if (level->resolved_map) {
        if (!level->resolved_map->groups.empty() && !level->resolved_map->groups[0].empty() &&
            gLevelMapGroups == level->resolved_map->groups[0].data()) {
            gLevelMapGroups = nullptr;
        }
        delete level->resolved_map;
    }
    BLOC_FreeBlocks(level->sectors);
    *level = {};
}
}
