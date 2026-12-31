#pragma once

#include "gex/engine/archive_file.h"
#include "gex/engine/fixed_arithmetic.h"
#include "gex/engine/cache_tag.h"

namespace gex {

struct SpriteImageHeader {
    int32_t width, height;
    int32_t x_offset, y_offset;
    uint8_t flags;
    int16_t cache_slot;
    bool expanded;
};

inline SpriteImageHeader read_sprite_image_header(const unsigned char *image) {
    return {signed_word_value(archive_word(image)),
            signed_word_value(archive_word(image + 4)),
            signed_word_value(archive_word(image + 8)),
            signed_word_value(archive_word(image + 12)),
            image[16],
            signed_half_value(archive_half(cache_tag(image + 18))),
            archive_half(image + 28) != 0};
}

struct SpriteImageSegment {
    uint8_t width, height;
    int16_t x, y;
};

inline SpriteImageSegment read_sprite_image_segment(const unsigned char *segment) {
    return {segment[2], segment[3], signed_half_value(archive_half(segment + 4)),
            signed_half_value(archive_half(segment + 6))};
}

} // namespace gex
