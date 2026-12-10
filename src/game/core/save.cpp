#include "gex/game/save.h"
#include "gex/game/password.h"

#include <cstring>

extern "C" {
extern int gCurrentLevelIndex;
extern int gCurrentLevelId;
extern unsigned char gLevelRemoteCollectionFlags[0x90];
extern unsigned char gLevelRemoteDiscoveryFlags[0x90];
extern unsigned char gRemotesGained[0x90];
extern unsigned char gLevelStartDoorFlags[0x90];
extern int gPlayerBonusRemoteCollectionMask;
extern unsigned char gBonusLevelState[7];
extern int gPlayerExtraLifeCount;
extern int gPlayerMaxHitPoints;
extern int gShowMapTutorials;
extern int gTitleScreenCheatProcessed;
extern int gMenuMainStateFlag;
extern int gLevelLoadedObjectListEnd;
extern int gLevelObjectListEnd;
extern char gRemoteObjectId[19];
extern char gRemoteLevelObjectId[8];
}

namespace {

constexpr std::uint32_t kSaveMagic = 0x56415347u; /* "GSAV" */
constexpr std::uint32_t kSaveVersion = 1u;

struct SaveSlotData {
    std::uint8_t occupied{0};
    std::int32_t current_level_index{0};
    std::int32_t current_level_id{0};
    std::uint8_t remote_collection_flags[GEX_SAVE_FLAG_ARRAY_SIZE]{};
    std::uint8_t remote_discovery_flags[GEX_SAVE_FLAG_ARRAY_SIZE]{};
    std::uint8_t remotes_gained[GEX_SAVE_FLAG_ARRAY_SIZE]{};
    std::uint8_t start_door_flags[GEX_SAVE_FLAG_ARRAY_SIZE]{};
    std::int32_t bonus_remote_mask{0};
    std::uint8_t bonus_level_state[GEX_SAVE_BONUS_STATE_SIZE]{};
    std::int32_t extra_life_count{4};
    std::int32_t max_hit_points{3};
    std::int32_t show_map_tutorials{1};
};

struct SaveFileData {
    std::int32_t last_slot{0};
    std::uint8_t audio_flags{0};
    SaveSlotData slots[GEX_SAVE_SLOT_COUNT]{};
};

/* Serialized sizes (fixed little-endian binary format):
 * Header: magic(4) + version(4) + crc32(4) + last_slot(1) + audio_flags(1) + reserved(2) = 16 bytes
 * Slot:   occupied(1) + pad(3) + cur_idx(4) + cur_id(4) + 4*0x90(576) + bonus_mask(4)
 *         + bonus_state(7) + pad(1) + lives(4) + max_hp(4) + tutorials(4) = 612 bytes
 * Total:  16 + 3 * 612 = 1852 bytes (fits in 4 Dreamcast VMU blocks with header + icon).
 */
constexpr std::size_t kHeaderSize = 16u;
constexpr std::size_t kSlotSize = 612u;
constexpr std::size_t kTotalSize = kHeaderSize + GEX_SAVE_SLOT_COUNT * kSlotSize;

SaveFileData gSaveData{};
bool gSaveInitialized = false;
int gActiveSlot = -1;
int gLastVhsSaved = 0;

void write_u32_le(std::uint8_t *dst, std::uint32_t v) {
    dst[0] = static_cast<std::uint8_t>(v & 0xFFu);
    dst[1] = static_cast<std::uint8_t>((v >> 8) & 0xFFu);
    dst[2] = static_cast<std::uint8_t>((v >> 16) & 0xFFu);
    dst[3] = static_cast<std::uint8_t>((v >> 24) & 0xFFu);
}

std::uint32_t read_u32_le(const std::uint8_t *src) {
    return static_cast<std::uint32_t>(src[0]) | (static_cast<std::uint32_t>(src[1]) << 8) |
           (static_cast<std::uint32_t>(src[2]) << 16) | (static_cast<std::uint32_t>(src[3]) << 24);
}

std::uint32_t compute_crc32(const std::uint8_t *data, std::size_t len) {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const std::uint32_t mask = -(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

int count_cleared_levels_from_flags(const std::uint8_t flags[GEX_SAVE_FLAG_ARRAY_SIZE]) {
    bool seen[GEX_SAVE_FLAG_ARRAY_SIZE]{};
    int count = 0;
    auto check_id = [&](unsigned char id) {
        if (id < GEX_SAVE_FLAG_ARRAY_SIZE && !seen[id]) {
            seen[id] = true;
            if ((flags[id] & 2u) != 0u)
                ++count;
        }
    };
    for (int i = 0; i < 19; ++i)
        check_id(static_cast<unsigned char>(gRemoteObjectId[i]));
    for (int i = 0; i < 8; ++i)
        check_id(static_cast<unsigned char>(gRemoteLevelObjectId[i]));
    check_id(8u);
    return count;
}

void serialize_save(const SaveFileData &src, std::uint8_t out[kTotalSize]) {
    std::memset(out, 0, kTotalSize);
    write_u32_le(out + 0, kSaveMagic);
    write_u32_le(out + 4, kSaveVersion);
    out[12] = static_cast<std::uint8_t>(src.last_slot >= 0 && src.last_slot < GEX_SAVE_SLOT_COUNT ? src.last_slot : 0);
    out[13] = src.audio_flags;
    out[14] = 0;
    out[15] = 0;

    std::size_t pos = kHeaderSize;
    for (int s = 0; s < GEX_SAVE_SLOT_COUNT; ++s) {
        const SaveSlotData &slot = src.slots[s];
        std::uint8_t *p = out + pos;
        p[0] = slot.occupied ? 1u : 0u;
        p[1] = p[2] = p[3] = 0u;
        write_u32_le(p + 4, static_cast<std::uint32_t>(slot.current_level_index));
        write_u32_le(p + 8, static_cast<std::uint32_t>(slot.current_level_id));
        std::memcpy(p + 12, slot.remote_collection_flags, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::memcpy(p + 12 + GEX_SAVE_FLAG_ARRAY_SIZE, slot.remote_discovery_flags, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::memcpy(p + 12 + 2 * GEX_SAVE_FLAG_ARRAY_SIZE, slot.remotes_gained, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::memcpy(p + 12 + 3 * GEX_SAVE_FLAG_ARRAY_SIZE, slot.start_door_flags, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::size_t off = 12 + 4 * GEX_SAVE_FLAG_ARRAY_SIZE;
        write_u32_le(p + off, static_cast<std::uint32_t>(slot.bonus_remote_mask));
        off += 4;
        std::memcpy(p + off, slot.bonus_level_state, GEX_SAVE_BONUS_STATE_SIZE);
        off += GEX_SAVE_BONUS_STATE_SIZE;
        p[off++] = 0u;
        write_u32_le(p + off, static_cast<std::uint32_t>(slot.extra_life_count));
        off += 4;
        write_u32_le(p + off, static_cast<std::uint32_t>(slot.max_hit_points));
        off += 4;
        write_u32_le(p + off, static_cast<std::uint32_t>(slot.show_map_tutorials));
        pos += kSlotSize;
    }

    const std::uint32_t crc = compute_crc32(out + 12, kTotalSize - 12);
    write_u32_le(out + 8, crc);
}

bool deserialize_save(const std::uint8_t *in, std::size_t len, SaveFileData &dst) {
    if (!in || len < kTotalSize)
        return false;
    if (read_u32_le(in + 0) != kSaveMagic)
        return false;
    if (read_u32_le(in + 4) != kSaveVersion)
        return false;
    const std::uint32_t stored_crc = read_u32_le(in + 8);
    const std::uint32_t actual_crc = compute_crc32(in + 12, kTotalSize - 12);
    if (stored_crc != actual_crc)
        return false;

    SaveFileData parsed{};
    parsed.last_slot = (in[12] < GEX_SAVE_SLOT_COUNT) ? static_cast<std::int32_t>(in[12]) : 0;
    parsed.audio_flags = in[13];

    std::size_t pos = kHeaderSize;
    for (int s = 0; s < GEX_SAVE_SLOT_COUNT; ++s) {
        SaveSlotData &slot = parsed.slots[s];
        const std::uint8_t *p = in + pos;
        slot.occupied = p[0] ? 1u : 0u;
        slot.current_level_index = static_cast<std::int32_t>(read_u32_le(p + 4));
        slot.current_level_id = static_cast<std::int32_t>(read_u32_le(p + 8));
        std::memcpy(slot.remote_collection_flags, p + 12, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::memcpy(slot.remote_discovery_flags, p + 12 + GEX_SAVE_FLAG_ARRAY_SIZE, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::memcpy(slot.remotes_gained, p + 12 + 2 * GEX_SAVE_FLAG_ARRAY_SIZE, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::memcpy(slot.start_door_flags, p + 12 + 3 * GEX_SAVE_FLAG_ARRAY_SIZE, GEX_SAVE_FLAG_ARRAY_SIZE);
        std::size_t off = 12 + 4 * GEX_SAVE_FLAG_ARRAY_SIZE;
        slot.bonus_remote_mask = static_cast<std::int32_t>(read_u32_le(p + off));
        off += 4;
        std::memcpy(slot.bonus_level_state, p + off, GEX_SAVE_BONUS_STATE_SIZE);
        off += GEX_SAVE_BONUS_STATE_SIZE + 1;
        slot.extra_life_count = static_cast<std::int32_t>(read_u32_le(p + off));
        off += 4;
        slot.max_hit_points = static_cast<std::int32_t>(read_u32_le(p + off));
        off += 4;
        slot.show_map_tutorials = static_cast<std::int32_t>(read_u32_le(p + off));
        pos += kSlotSize;
    }

    dst = parsed;
    return true;
}

void capture_globals_into_slot(SaveSlotData &slot) {
    slot.occupied = 1u;
    slot.current_level_index = gCurrentLevelIndex;
    slot.current_level_id = gCurrentLevelId;
    std::memcpy(slot.remote_collection_flags, gLevelRemoteCollectionFlags, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memcpy(slot.remote_discovery_flags, gLevelRemoteDiscoveryFlags, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memcpy(slot.remotes_gained, gRemotesGained, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memcpy(slot.start_door_flags, gLevelStartDoorFlags, GEX_SAVE_FLAG_ARRAY_SIZE);
    slot.bonus_remote_mask = gPlayerBonusRemoteCollectionMask;
    std::memcpy(slot.bonus_level_state, gBonusLevelState, GEX_SAVE_BONUS_STATE_SIZE);
    slot.extra_life_count = gPlayerExtraLifeCount;
    slot.max_hit_points = gPlayerMaxHitPoints;
    slot.show_map_tutorials = gShowMapTutorials;
}

void apply_slot_to_globals(const SaveSlotData &slot) {
    std::memset(gLevelRemoteCollectionFlags, 0, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memset(gLevelRemoteDiscoveryFlags, 0, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memset(gRemotesGained, 0, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memset(gLevelStartDoorFlags, 0, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memset(gBonusLevelState, 0, GEX_SAVE_BONUS_STATE_SIZE);
    if (!slot.occupied) {
        gLevelRemoteCollectionFlags[49] = 1;
        gLevelRemoteCollectionFlags[3] = 1;
        gLevelRemoteCollectionFlags[62] = 1;
        gLevelRemoteCollectionFlags[55] = 1;
        gShowMapTutorials = 1;
        gCurrentLevelIndex = 0x37;
        gCurrentLevelId = 0x31;
        gPlayerBonusRemoteCollectionMask = 0;
        gPlayerExtraLifeCount = 4;
        gPlayerMaxHitPoints = 3;
        return;
    }
    gCurrentLevelIndex = slot.current_level_index;
    gCurrentLevelId = slot.current_level_id;
    std::memcpy(gLevelRemoteCollectionFlags, slot.remote_collection_flags, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memcpy(gLevelRemoteDiscoveryFlags, slot.remote_discovery_flags, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memcpy(gRemotesGained, slot.remotes_gained, GEX_SAVE_FLAG_ARRAY_SIZE);
    std::memcpy(gLevelStartDoorFlags, slot.start_door_flags, GEX_SAVE_FLAG_ARRAY_SIZE);
    gLevelRemoteCollectionFlags[55] = 1;
    gPlayerBonusRemoteCollectionMask = slot.bonus_remote_mask;
    std::memcpy(gBonusLevelState, slot.bonus_level_state, GEX_SAVE_BONUS_STATE_SIZE);
    gPlayerExtraLifeCount = slot.extra_life_count > 0 ? slot.extra_life_count : 4;
    gPlayerMaxHitPoints = slot.max_hit_points > 0 ? slot.max_hit_points : 3;
    gShowMapTutorials = slot.show_map_tutorials;
}

std::uint8_t pack_audio_flags() {
    std::uint8_t f = 0;
    if (gMenuMainStateFlag)
        f |= 1u;
    if (gLevelLoadedObjectListEnd)
        f |= 2u;
    if (gLevelObjectListEnd)
        f |= 4u;
    return f;
}

} // namespace

extern "C" void gex_save_init(void) {
    if (gSaveInitialized)
        return;
    gSaveInitialized = true;
    gex_save_reload();
}

extern "C" int gex_save_reload(void) {
    gSaveInitialized = true;
    std::uint8_t buf[kTotalSize]{};
    std::size_t got = 0;
    if (!gex_platform_save_read(buf, sizeof(buf), &got)) {
        gSaveData = SaveFileData{};
        return 0;
    }
    SaveFileData parsed{};
    if (!deserialize_save(buf, got, parsed)) {
        gSaveData = SaveFileData{};
        return 0;
    }
    gSaveData = parsed;
    return 1;
}

extern "C" int gex_save_flush(void) {
    if (!gSaveInitialized)
        gex_save_init();
    gSaveData.audio_flags = pack_audio_flags();
    std::uint8_t buf[kTotalSize]{};
    serialize_save(gSaveData, buf);
    return gex_platform_save_write(buf, sizeof(buf)) ? 1 : 0;
}

extern "C" int gex_save_get_active_slot(void) {
    return gActiveSlot;
}

extern "C" void gex_save_set_active_slot(int slot) {
    if (slot >= 0 && slot < GEX_SAVE_SLOT_COUNT) {
        gActiveSlot = slot;
        gSaveData.last_slot = slot;
    } else {
        gActiveSlot = -1;
    }
}

extern "C" int gex_save_get_last_slot(void) {
    if (!gSaveInitialized)
        gex_save_init();
    return (gSaveData.last_slot >= 0 && gSaveData.last_slot < GEX_SAVE_SLOT_COUNT) ? gSaveData.last_slot : 0;
}

extern "C" int gex_save_get_slot_summary(int slot, GexSaveSlotSummary *out_summary) {
    if (!gSaveInitialized)
        gex_save_init();
    if (!out_summary || slot < 0 || slot >= GEX_SAVE_SLOT_COUNT)
        return 0;
    const SaveSlotData &s = gSaveData.slots[slot];
    out_summary->occupied = s.occupied ? 1 : 0;
    out_summary->levels_cleared = s.occupied ? count_cleared_levels_from_flags(s.remote_collection_flags) : 0;
    out_summary->current_level_index = s.occupied ? s.current_level_index : 0;
    out_summary->extra_lives = s.occupied ? s.extra_life_count : 4;
    out_summary->max_hit_points = s.occupied ? s.max_hit_points : 3;
    return 1;
}

extern "C" int gex_save_commit_slot(int slot) {
    if (!gSaveInitialized)
        gex_save_init();
    if (slot < 0 || slot >= GEX_SAVE_SLOT_COUNT)
        return 0;
    capture_globals_into_slot(gSaveData.slots[slot]);
    gSaveData.last_slot = slot;
    gActiveSlot = slot;
    return gex_save_flush();
}

extern "C" int gex_save_export_password(int slot, char *password) {
    gex_save_init();
    if (!password || slot < 0 || slot >= GEX_SAVE_SLOT_COUNT || !gSaveData.slots[slot].occupied)
        return 0;
    const auto &saved = gSaveData.slots[slot];
    gex::encode_password(password, saved.current_level_index, saved.remote_collection_flags,
                         saved.remote_discovery_flags, saved.bonus_remote_mask);
    return 1;
}

extern "C" int gex_save_commit_active(void) {
    if (gActiveSlot < 0 || gActiveSlot >= GEX_SAVE_SLOT_COUNT)
        return 0;
    if (gTitleScreenCheatProcessed)
        return 0;
    return gex_save_commit_slot(gActiveSlot);
}

extern "C" int gex_save_load_slot(int slot) {
    if (!gSaveInitialized)
        gex_save_init();
    if (slot < 0 || slot >= GEX_SAVE_SLOT_COUNT)
        return 0;
    gActiveSlot = slot;
    gSaveData.last_slot = slot;
    apply_slot_to_globals(gSaveData.slots[slot]);
    return 1;
}

extern "C" int gex_save_erase_slot(int slot) {
    if (!gSaveInitialized)
        gex_save_init();
    if (slot < 0 || slot >= GEX_SAVE_SLOT_COUNT)
        return 0;
    gSaveData.slots[slot] = SaveSlotData{};
    if (gActiveSlot == slot)
        gActiveSlot = -1;
    return gex_save_flush();
}

extern "C" int gex_save_copy_slot(int src_slot, int dst_slot) {
    if (!gSaveInitialized)
        gex_save_init();
    if (src_slot < 0 || src_slot >= GEX_SAVE_SLOT_COUNT || dst_slot < 0 || dst_slot >= GEX_SAVE_SLOT_COUNT)
        return 0;
    if (src_slot == dst_slot)
        return 1;
    gSaveData.slots[dst_slot] = gSaveData.slots[src_slot];
    gSaveData.last_slot = dst_slot;
    return gex_save_flush();
}

extern "C" int gex_save_count_current_cleared_levels(void) {
    return count_cleared_levels_from_flags(gLevelRemoteCollectionFlags);
}

extern "C" void gex_save_set_last_vhs_result(int saved) {
    gLastVhsSaved = saved ? 1 : 0;
}

extern "C" int gex_save_get_last_vhs_result(void) {
    return gLastVhsSaved;
}
