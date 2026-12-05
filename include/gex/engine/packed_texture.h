#pragma once

#include "gex/engine/block_requests.h"
#include "gex/engine/image_cache.h"
#include "gex/engine/vram_uploads.h"

extern "C" void image_cache_allocate_packed_texture_rectangle(Rect16 *);

namespace gex {
struct PackedTextureLinks {
    const unsigned char *cursor;

    uint32_t next() {
        const auto link = archive_word(cursor);
        cursor += retail_block_word_bytes;
        return link;
    }
};

inline Rect16 texture_rectangle(const unsigned char *image) {
    return {0, 0, static_cast<int16_t>(signed_half_value(archive_half(image))),
            static_cast<int16_t>(signed_half_value(archive_half(image + 2)))};
}

inline const unsigned char *texture_location(void *table, uint32_t link) {
    return LINK_RESOLVE(static_cast<unsigned char **>(table), link);
}
} // namespace gex
