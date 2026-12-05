#pragma once

#include <cstdint>

namespace gex {
constexpr unsigned sound_count = 281;
bool load_retail_sound_sizes(const char *path);
bool open_sound_bank();
} // namespace gex

extern "C" {
extern unsigned char *gSFXTable;
extern int gSndSizes[gex::sound_count];
extern unsigned char *gSNDPointerArray[gex::sound_count];
extern uint32_t gex_sound_bank_bytes;
}
