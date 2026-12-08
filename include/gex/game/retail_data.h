#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace gex {

template <std::size_t N>
bool verify_retail_table(const char *source, const std::array<std::uint8_t, N> &bytes, std::uint32_t expected_hash) {
    std::uint32_t hash = 2166136261u;
    for (auto byte : bytes)
        hash = (hash ^ byte) * 16777619u;
    if (hash != expected_hash) {
        std::fprintf(stderr, "%s: retail data checksum differs\n", source);
        return false;
    }
    return true;
}

template <std::size_t N>
bool read_retail_table(const char *path, std::array<std::uint8_t, N> &bytes, std::uint32_t expected_hash) {
    auto *file = std::fopen(path, "rb");
    if (!file) {
        std::perror(path);
        return false;
    }
    const bool size_ok = std::fread(bytes.data(), 1, bytes.size(), file) == bytes.size() && std::fgetc(file) == EOF &&
                         !std::ferror(file);
    const bool closed = std::fclose(file) == 0;
    if (!size_ok || !closed) {
        std::fprintf(stderr, "%s: could not read exactly %zu bytes of retail data\n", path, bytes.size());
        return false;
    }
    return verify_retail_table(path, bytes, expected_hash);
}

bool load_retail_data_from_exe(const char *exe_path);
bool load_retail_tables_from_exe_file(std::FILE *file, const char *exe_path);
bool retail_tables_loaded();

} // namespace gex
