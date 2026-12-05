// Packed link: table selector in bits 20..30, even byte offset in bits 1..19.
#include "gex/engine/block_requests.h"
extern "C" unsigned char *LINK_RESOLVE(unsigned char **table, uint32_t packedLink) {
    const auto index = (packedLink >> 20) & 0x7ffu;
    auto *block = table[index];
    return reinterpret_cast<unsigned char *>(block) + (packedLink & 0xffffeu);
}
