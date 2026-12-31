#pragma once

#include "render_kernel.h"

typedef struct JaguarRawPageLookup {
    JaguarTexturePage page;
    const uint8_t *image;
    uint32_t count, index;
    const uint8_t *result;
} JaguarRawPageLookup;

#if UINTPTR_MAX == UINT32_MAX
#ifdef __cplusplus
static_assert(sizeof(JaguarRawPageLookup) == 24, "CPU/DSP raw-page lookup ABI");
#else
_Static_assert(sizeof(JaguarRawPageLookup) == 24, "CPU/DSP raw-page lookup ABI");
#endif
#endif

static inline uint32_t jag_raw_index_word(const uint8_t *source) {
    return ((uint32_t)source[0] << 24) | ((uint32_t)source[1] << 16) | ((uint32_t)source[2] << 8) | source[3];
}

static inline uint16_t jag_raw_source_word(const uint8_t *source, unsigned flags) {
    if (flags & JAG_ROM_TEXTURE)
        return (uint16_t)(source[0] | ((unsigned)source[1] << 8));
    uint16_t value;
    __builtin_memcpy(&value, source, sizeof(value));
    return flags & JAG_NATIVE_TEXTURE ? jag_native_word(value) : value;
}

static inline const uint8_t *jag_resolve_page(const JaguarTexturePage *page, const uint8_t *image, unsigned count,
                                              unsigned index, void (*service)(void)) {
    uint32_t hash = 2166136261u;
    for (unsigned y = 0; y < 16; ++y) {
        if (service)
            service();
        const uint8_t *source = (const uint8_t *)page->words + y * page->stride * 2;
        for (unsigned x = 0; x < 8; ++x)
            hash = ((((hash << 5) | (hash >> 27)) + jag_raw_source_word(source + x * 2, page->flags)) ^ 0x9e3779b9u);
    }
    unsigned low = 0, high = count;
    while (low < high) {
        if (service)
            service();
        const unsigned middle = low + (high - low) / 2;
        if (jag_raw_index_word(image + index + middle * 8) < hash)
            low = middle + 1;
        else
            high = middle;
    }
    for (unsigned i = low; i < count; ++i) {
        if (service)
            service();
        const uint8_t *entry = image + index + i * 8;
        if (jag_raw_index_word(entry) != hash)
            break;
        const uint8_t *raw = image + jag_raw_index_word(entry + 4);
        unsigned matches = 1;
        for (unsigned y = 0; y < 16 && matches; ++y) {
            if (service)
                service();
            const uint8_t *source = (const uint8_t *)page->words + y * page->stride * 2;
            for (unsigned x = 0; x < 8 && matches; ++x) {
                const uint8_t *word = raw + (y * 8 + x) * 2;
                matches =
                    (uint16_t)(word[0] | ((unsigned)word[1] << 8)) == jag_raw_source_word(source + x * 2, page->flags);
            }
        }
        if (matches)
            return raw;
    }
    return 0;
}
