#pragma once

#include "gex/engine/archive_file.h"
#include <cstddef>
#include <cstring>

namespace gex {

template <typename Scalar> inline void decode_retail_scalars(unsigned char *bytes, std::size_t count) {
    static_assert(sizeof(Scalar) == 2 || sizeof(Scalar) == 4, "retail scalar width");
    for (std::size_t i = 0; i < count; ++i, bytes += sizeof(Scalar)) {
        const auto value = static_cast<Scalar>(sizeof(Scalar) == 2 ? archive_half(bytes) : archive_word(bytes));
        std::memcpy(bytes, &value, sizeof(value));
    }
}

} // namespace gex
