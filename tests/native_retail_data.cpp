#include "gex/engine/retail_scalar_data.h"
#include "gex/engine/unaligned.h"

#include <array>
#include <cstdio>

#ifndef GEX_NATIVE_RETAIL_PROBE
#include "gex/game/retail_data.h"
#include "gex/game/ui_api.h"
#include "gex/game/level_blocks.h"
#include "gex/engine/level_api.h"
#include "gex/game/tile_attributes.h"
#include "gex/engine/glob_runtime.h"
extern "C" {
extern int gPlayerCollisionLeftExtentByState[90];
extern int gPlayerCollisionRightExtentByState[90];
extern int gPlayerCameraOffsetXByState[90];
extern int kPlayerTurnFrameIndices[7];
extern short gMenuPauseControlKeys[138 * 27];
extern unsigned char gPlayerRemoteCollectionMaskByType[8];
extern unsigned char gRemoteCollectionMaskById;
extern const unsigned char *gAnimatedObjectPalettes[1];
extern uint32_t *gGraphicsFrameBufferPointers[3];
extern char gMenuButtonNameStrings[];
int TILES_CheckOneXPoint(void *, GXObject *, int (*)(GXObject *, unsigned char *), int);
}
#endif

namespace {
bool test_mixed_scalars() {
    std::array<unsigned char, 23> bytes{};
    auto *record = bytes.data() + 1;
    record[0] = 'A';
    record[1] = 'B';
    gex::write_archive_half(record + 2, 0x8102);
    gex::write_archive_half(record + 4, 0xfedc);
    record[6] = 'C';
    gex::write_archive_word(record + 7, 0x89abcdef);
    gex::write_archive_word(record + 11, 0x12345678);
    gex::write_archive_word(record + 15, 0xffffff01);
    const auto original = bytes;
    gex::decode_retail_scalars<uint16_t>(record + 2, 2);
    gex::decode_retail_scalars<uint32_t>(record + 7, 2);
    bool ok = gex::load_native_u16(record + 2) == 0x8102 && gex::load_native_u16(record + 4) == 0xfedc &&
              gex::load_native_u32(record + 7) == 0x89abcdef && gex::load_native_u32(record + 11) == 0x12345678;
    for (unsigned i : {0u, 1u, 6u, 15u, 16u, 17u, 18u, 19u, 20u, 21u})
        ok &= record[i] == original[i + 1];
    return ok && bytes[0] == original[0];
}

#ifndef GEX_NATIVE_RETAIL_PROBE
unsigned contacts;
int record_contact(void *, unsigned char *) {
    ++contacts;
    return 1;
}

bool test_boundary_contacts() {
    unsigned char map[16]{};
    gex::write_archive_word(map + 4, 100 << 16);
    gex::write_archive_word(map + 8, 100 << 16);
    gex::LevelState level{};
    level.map = map;
    auto *old_level = gBlockAnims;
    const auto old0 = gex_tile_attributes[0];
    const auto old1 = gex_tile_attributes[1];
    const auto old4 = gex_tile_attributes[4];
    for (unsigned index : {0u, 1u, 4u})
        gex_tile_attributes[index].handlers[1] = gex_tile_attributes[index].handlers[2] = record_contact;
    gBlockAnims = &level;
    GXObFrame frame{};
    GXObFrame *frames[]{&frame};
    GXObFrame **groups[]{frames};
    Glob glob{};
    glob.gxlob_anims = groups;
    GXObject object{};
    object.set_load_data(&glob);
    const int xs[]{-65536, 100 << 16, 50 << 16, 50 << 16};
    const int ys[]{0, 0, -65536, 100 << 16};
    contacts = 0;
    for (unsigned i = 0; i < 4; ++i) {
        object.gob_xpos = xs[i];
        object.gob_ypos = ys[i];
        TILES_CheckOneXPoint(nullptr, &object, nullptr, 0);
    }
    gBlockAnims = old_level;
    gex_tile_attributes[0] = old0;
    gex_tile_attributes[1] = old1;
    gex_tile_attributes[4] = old4;
    return contacts == 4;
}

bool read_retail(std::FILE *file, uint32_t address, unsigned char *bytes, std::size_t count) {
    return std::fseek(file, static_cast<long>(0x4f000u + address - 0x451000u), SEEK_SET) == 0 &&
           std::fread(bytes, 1, count, file) == count;
}

bool check_scalars(std::FILE *file, uint32_t address, const void *data, std::size_t count, unsigned width) {
    const auto *native = static_cast<const unsigned char *>(data);
    unsigned char packed[4];
    for (std::size_t i = 0; i < count; ++i) {
        if (!read_retail(file, address + static_cast<uint32_t>(i * width), packed, width))
            return false;
        if (width == 2 ? gex::load_native_u16(native + i * width) != gex::archive_half(packed)
                       : gex::load_native_u32(native + i * width) != gex::archive_word(packed))
            return false;
    }
    return true;
}

bool check_bytes(std::FILE *file, uint32_t address, const void *data, std::size_t count) {
    std::array<unsigned char, 0xb8> bytes{};
    return count <= bytes.size() && read_retail(file, address, bytes.data(), count) &&
           std::memcmp(data, bytes.data(), count) == 0;
}

bool test_retail_tables(const char *path) {
    if (!gex::load_retail_data_from_exe(path))
        return false;
    auto *file = std::fopen(path, "rb");
    if (!file)
        return false;
    bool ok = check_scalars(file, 0x456b08, gPlayerCollisionLeftExtentByState, 90, 4) &&
              check_scalars(file, 0x456c70, gPlayerCollisionRightExtentByState, 90, 4) &&
              check_scalars(file, 0x456dd8, gPlayerCameraOffsetXByState, 90, 4) &&
              check_scalars(file, 0x45aa80, kPlayerTurnFrameIndices, 7, 4) &&
              check_scalars(file, 0x4517f0, gMenuPauseControlKeys, 138 * 27, 2) &&
              check_bytes(file, 0x4588d0, gPlayerRemoteCollectionMaskByType, 8) &&
              check_bytes(file, 0x459080, &gRemoteCollectionMaskById, 4) &&
              check_bytes(file, 0x45b158, gAnimatedObjectPalettes[0], 0xb8);
    for (unsigned i = 0; i < 8; ++i) {
        ok &= check_bytes(file, 0x4560f0 + i * 12, gMenuButtonNameStrings + i * 12, 4);
        ok &= check_scalars(file, 0x4560f4 + i * 12, &gMenuButtonAssignmentTable[i], 2, 4);
    }
    for (unsigned i = 0; i < 3; ++i)
        ok &= check_bytes(file, 0x460688 + i * 40, gGraphicsFrameBufferPointers[i], 40);
    std::fclose(file);
    return ok;
}
#endif
} // namespace

int main(int argc, char **argv) {
    bool ok = test_mixed_scalars();
#ifndef GEX_NATIVE_RETAIL_PROBE
    ok &= test_boundary_contacts();
    if (argc == 2)
        ok &= test_retail_tables(argv[1]);
    else
#else
    (void)argv;
#endif
        ok &= argc == 1;
    if (!ok)
        std::fputs("Retail scalar/serialized-byte boundary regression\n", stderr);
    return ok ? 0 : 1;
}
