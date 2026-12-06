#pragma once

#include <cstddef>
#include <cstdint>

namespace gex {
constexpr unsigned sound_count = 281;
bool load_retail_sound_sizes(const char *path);
bool load_retail_sound_sizes_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name);
bool open_sound_bank();
} // namespace gex

extern "C" {
extern unsigned char *gSFXTable;
extern int gSndSizes[gex::sound_count];
extern unsigned char *gSNDPointerArray[gex::sound_count];
extern uint32_t gex_sound_bank_bytes;
}
