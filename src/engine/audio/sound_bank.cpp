#include "gex/engine/sound_bank.h"
#include "gex/game/retail_data.h"

extern "C" {
unsigned char *gSFXTable;
int gSndSizes[gex::sound_count];
unsigned char *gSNDPointerArray[gex::sound_count];
char kStrAudioBankSfxGexSfx[] = "SFX\\GEX.SFX";
uint32_t gex_sound_bank_bytes;
extern const unsigned char kStrAudioBankAfterSNDLoadSoundsFreeblocks[] = "After SND_LoadSounds, freeblocks = %ld\n";

void gex_sound_bank_error(const char *path, const char *message) {
    std::fprintf(stderr, "%s: %s\n", path, message);
}
}

namespace {
bool apply_retail_sound_sizes(const char *source_name, const std::array<std::uint8_t, gex::sound_count * 4> &bytes) {
    constexpr uint32_t bank_size = 1640714;
    std::array<int, gex::sound_count> sizes;
    uint32_t total = 0;
    for (unsigned i = 0; i < gex::sound_count; ++i) {
        const auto *entry = bytes.data() + i * 4;
        const auto size = std::uint32_t{entry[0]} | (std::uint32_t{entry[1]} << 8) | (std::uint32_t{entry[2]} << 16) |
                          (std::uint32_t{entry[3]} << 24);
        if (size > bank_size - total) {
            gex_sound_bank_error(source_name, "sample exceeds the retail sound bank");
            return false;
        }
        sizes[i] = static_cast<int>(size);
        total += size;
    }
    if (total != bank_size) {
        gex_sound_bank_error(source_name, "sample sizes do not cover the retail sound bank");
        return false;
    }
    for (unsigned i = 0; i < gex::sound_count; ++i)
        gSndSizes[i] = sizes[i];
    gex_sound_bank_bytes = total;
    return true;
}
} // namespace

bool gex::load_retail_sound_sizes(const char *path) {
    std::array<std::uint8_t, sound_count * 4> bytes;
    if (!read_retail_table(path, bytes, 0xbdaba77eu))
        return false;
    return apply_retail_sound_sizes(path, bytes);
}

bool gex::load_retail_sound_sizes_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name) {
    std::array<std::uint8_t, sound_count * 4> bytes;
    if (!data || size != bytes.size()) {
        gex_sound_bank_error(source_name, "unexpected retail sound size table length");
        return false;
    }
    for (std::size_t i = 0; i < bytes.size(); ++i)
        bytes[i] = data[i];
    if (!verify_retail_table(source_name, bytes, 0xbdaba77eu))
        return false;
    return apply_retail_sound_sizes(source_name, bytes);
}
