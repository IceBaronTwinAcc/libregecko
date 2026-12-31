#include "cartridge.h"

#include <cstring>

namespace gex::jaguar {
namespace {
constexpr std::size_t header_size = 16, entry_size = 64, path_size = 48;

std::uint32_t word(const std::uint8_t *p) {
    return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | p[3];
}

char folded(char c) {
    if (c == '\\')
        return '/';
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 'a' - 'A') : c;
}

bool same_path(const char *a, const char *b) {
    while (*a && folded(*a) == folded(*b)) {
        ++a;
        ++b;
    }
    return *a == *b;
}

bool valid_path(const char *p) {
    if (!*p || *p == '/' || *p == '\\')
        return false;
    const char *component = p;
    for (;; ++p) {
        if (*p && *p != '/' && *p != '\\') {
            if (static_cast<unsigned char>(*p) < 32 || *p == ':')
                return false;
            continue;
        }
        const auto size = p - component;
        if (!size || (size == 1 && component[0] == '.') || (size == 2 && component[0] == '.' && component[1] == '.'))
            return false;
        if (!*p)
            return true;
        component = p + 1;
    }
}
} // namespace

bool Cartridge::mount(const void *image, std::size_t capacity) {
    image_ = nullptr;
    count_ = 0;
    if (!image || capacity < header_size)
        return false;
    const auto *bytes = static_cast<const std::uint8_t *>(image);
    const bool native_textures = !std::memcmp(bytes, "LGJFS002", 8);
    if (!native_textures && std::memcmp(bytes, "LGJFS001", 8))
        return false;
    const auto count = word(bytes + 8), size = word(bytes + 12);
    if (!count || count > 32 || size > capacity || size < header_size + count * entry_size)
        return false;
    std::uint32_t previous_end = header_size + count * entry_size;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto *entry = bytes + header_size + i * entry_size;
        const auto *path = reinterpret_cast<const char *>(entry);
        const auto offset = word(entry + 48), length = word(entry + 52);
        const auto native_offset = word(entry + 56), native_size = word(entry + 60);
        if (!std::memchr(path, 0, path_size) || !valid_path(path) || offset % 8192 || offset < previous_end ||
            offset > size || length > size - offset)
            return false;
        for (std::uint32_t j = 0; j < i; ++j)
            if (same_path(path, reinterpret_cast<const char *>(bytes + header_size + j * entry_size)))
                return false;
        previous_end = offset + length;
        if (native_offset) {
            if (!native_textures || native_offset % 8192 || native_offset < previous_end || native_size != length ||
                native_offset > size || native_size > size - native_offset)
                return false;
            previous_end = native_offset + native_size;
        } else if (native_size) {
            return false;
        }
    }
    image_ = bytes;
    count_ = count;
    return true;
}

const std::uint8_t *Cartridge::native4(const void *source, std::size_t size) const {
    if (!image_ || !source || !size)
        return nullptr;
    const auto address = reinterpret_cast<std::uintptr_t>(source);
    for (std::uint32_t i = 0; i < count_; ++i) {
        const auto *entry = image_ + header_size + i * entry_size;
        const auto offset = word(entry + 48), length = word(entry + 52), converted = word(entry + 56);
        const auto start = reinterpret_cast<std::uintptr_t>(image_ + offset);
        if (converted && address >= start && address - start < length && size <= length - (address - start))
            return image_ + converted + (address - start);
    }
    return nullptr;
}

RomFile Cartridge::find(const char *path) const {
    if (!image_ || !path)
        return {};
    while (path[0] == '.' && (path[1] == '/' || path[1] == '\\'))
        path += 2;
    if (!valid_path(path))
        return {};
    for (std::uint32_t i = 0; i < count_; ++i) {
        const auto *entry = image_ + header_size + i * entry_size;
        if (same_path(path, reinterpret_cast<const char *>(entry)))
            return {image_ + word(entry + 48), word(entry + 52)};
    }
    return {};
}

Cartridge &cartridge() {
    static Cartridge volume;
    return volume;
}
} // namespace gex::jaguar
