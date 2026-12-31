#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

enum class AssetOrigin { Begin, Current, End };

void *gex_cdio_open(const char *path);
bool gex_cdio_read(void *handle, void *data, std::uint32_t size, std::uint32_t *count);
bool gex_cdio_seek(void *handle, std::int64_t distance, AssetOrigin origin);
bool gex_cdio_size(void *handle, std::uint32_t *size);
bool gex_cdio_close(void *handle);
void gex_cdio_debug(const char *text);
int gex_cdio_format_path(char *path, const char *format, ...);
#ifdef __DREAMCAST__
void gex_cdio_prefetch_range(void *handle, std::uint32_t offset, std::uint32_t length);
#else
inline void gex_cdio_prefetch_range(void *, std::uint32_t, std::uint32_t) {}
#endif

namespace gex {

struct AssetMemoryView {
    const std::uint8_t *data{};
    std::uint32_t size{};
};
using AssetMemoryMapper = AssetMemoryView (*)(void *handle);

// Writable persistent storage abstraction for saves/settings (e.g. Dreamcast VMU, SD, or desktop user dir).
class StorageBackend {
  public:
    virtual ~StorageBackend() = default;
    virtual bool exists(const char *name) const = 0;
    virtual bool read_file(const char *name, std::vector<std::uint8_t> &out) = 0;
    virtual bool write_file(const char *name, const void *data, std::size_t size) = 0;
};

namespace detail {
inline AssetMemoryMapper &asset_mapper_slot() {
    static AssetMemoryMapper mapper = nullptr;
    return mapper;
}
inline StorageBackend *&storage_slot() {
    static StorageBackend *storage = nullptr;
    return storage;
}
} // namespace detail

// Mapped bytes remain read-only and valid until the mapper is unbound, including after closing the handle.
inline void bind_asset_memory_mapper(AssetMemoryMapper mapper) {
    detail::asset_mapper_slot() = mapper;
}

inline AssetMemoryView map_asset_memory(void *handle) {
    const auto mapper = detail::asset_mapper_slot();
    return mapper ? mapper(handle) : AssetMemoryView{};
}

inline void bind_storage_backend(StorageBackend *storage) {
    detail::storage_slot() = storage;
}

inline StorageBackend *active_storage_backend() {
    return detail::storage_slot();
}

} // namespace gex
