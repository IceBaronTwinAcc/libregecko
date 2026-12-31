#pragma once

namespace gex {
namespace detail {
using CacheTagMapper = unsigned char *(*)(const unsigned char *);
inline CacheTagMapper &cache_tag_mapper() {
    static CacheTagMapper mapper = nullptr;
    return mapper;
}
} // namespace detail

inline unsigned char *cache_tag(const unsigned char *address) {
    const auto mapper = detail::cache_tag_mapper();
    return mapper ? mapper(address) : const_cast<unsigned char *>(address);
}
} // namespace gex
