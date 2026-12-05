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

bool gex::load_retail_sound_sizes(const char *path) {
    constexpr uint32_t bank_size = 1640714;
    std::array<std::uint8_t, sound_count * 4> bytes;
    if (!read_retail_table(path, bytes, 0xbdaba77eu))
        return false;
    std::array<int, sound_count> sizes;
    uint32_t total = 0;
    for (unsigned i = 0; i < sound_count; ++i) {
        const auto *entry = bytes.data() + i * 4;
        const auto size = std::uint32_t{entry[0]} | (std::uint32_t{entry[1]} << 8) | (std::uint32_t{entry[2]} << 16) |
                          (std::uint32_t{entry[3]} << 24);
        if (size > bank_size - total) {
            gex_sound_bank_error(path, "sample exceeds the retail sound bank");
            return false;
        }
        sizes[i] = static_cast<int>(size);
        total += size;
    }
    if (total != bank_size) {
        gex_sound_bank_error(path, "sample sizes do not cover the retail sound bank");
        return false;
    }
    for (unsigned i = 0; i < sound_count; ++i)
        gSndSizes[i] = sizes[i];
    gex_sound_bank_bytes = total;
    return true;
}
