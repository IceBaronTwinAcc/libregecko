#pragma once

#include "render_kernel.h"

typedef struct JaguarTextureTransfer {
    uint16_t *destination;
    const uint8_t *source;
    uint32_t width, height, destination_stride, source_stride, little_endian;
} JaguarTextureTransfer;

#if UINTPTR_MAX == UINT32_MAX
#ifdef __cplusplus
static_assert(sizeof(JaguarTextureTransfer) == 28, "CPU/DSP texture-transfer ABI");
#else
_Static_assert(sizeof(JaguarTextureTransfer) == 28, "CPU/DSP texture-transfer ABI");
#endif
#endif

static inline void jag_upload_texture(const JaguarTextureTransfer *transfer, void (*service)(void)) {
    for (unsigned y = 0; y < transfer->height; ++y) {
        service();
        const uint8_t *source = transfer->source + y * transfer->source_stride * 2;
        uint16_t *destination = transfer->destination + y * transfer->destination_stride;
        for (unsigned x = 0; x < transfer->width; ++x) {
            uint16_t word;
            if (transfer->little_endian)
                word = (uint16_t)(source[x * 2] | ((unsigned)source[x * 2 + 1] << 8));
            else
                __builtin_memcpy(&word, source + x * 2, sizeof(word));
            destination[x] = jag_encode_word(word);
        }
    }
}
