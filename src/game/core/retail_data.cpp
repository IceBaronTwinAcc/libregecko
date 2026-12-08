#include "gex/game/retail_data.h"
#include "gex/engine/sound_bank.h"
#include "gex/game/level_directory.h"
#include "gex/game/string_resources.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

bool read_span(std::FILE *file, long offset, std::uint8_t *dst, std::size_t size, const char *exe_path) {
    if (std::fseek(file, offset, SEEK_SET) != 0 || std::fread(dst, 1, size, file) != size) {
        std::fprintf(stderr, "%s: failed reading %zu bytes at offset 0x%lx\n", exe_path, size,
                     static_cast<unsigned long>(offset));
        return false;
    }
    return true;
}

bool extract_strings_from_exe(std::FILE *file, const char *exe_path, std::vector<std::uint8_t> &out) {
    // RT_STRING blocks 1-3, language 0x0409, in the retail PE's .rsrc section.
    struct RsrcBlock {
        std::uint32_t rva;
        std::uint32_t size;
    };
    constexpr std::array<RsrcBlock, 3> blocks = {{
        {0xf2fc0u, 0x152u},
        {0xf3114u, 0x15eu},
        {0xf3274u, 0x624u},
    }};
    constexpr std::uint32_t rsrc_file_offset = 0x61c00u;
    constexpr std::uint32_t rsrc_rva = 0xa7000u;

    out.clear();
    out.reserve(1130);
    std::vector<std::uint8_t> raw;

    for (const auto &block : blocks) {
        raw.resize(block.size);
        const long file_offset = static_cast<long>(rsrc_file_offset + block.rva - rsrc_rva);
        if (!read_span(file, file_offset, raw.data(), raw.size(), exe_path))
            return false;

        std::size_t pos = 0;
        for (int i = 0; i < 16; ++i) {
            if (pos + 2 > raw.size()) {
                std::fprintf(stderr, "%s: truncated string resource block at RVA 0x%x\n", exe_path, block.rva);
                return false;
            }
            const std::uint16_t units =
                static_cast<std::uint16_t>(raw[pos] | (static_cast<std::uint16_t>(raw[pos + 1]) << 8));
            pos += 2;
            const std::size_t byte_len = static_cast<std::size_t>(units) * 2u;
            if (pos + byte_len > raw.size()) {
                std::fprintf(stderr, "%s: invalid string resource length at RVA 0x%x\n", exe_path, block.rva);
                return false;
            }
            for (std::uint16_t u = 0; u < units; ++u) {
                const std::uint16_t ch =
                    static_cast<std::uint16_t>(raw[pos] | (static_cast<std::uint16_t>(raw[pos + 1]) << 8));
                pos += 2;
                if (ch >= 0x80u) {
                    std::fprintf(stderr, "%s: non-ASCII character in string resource at RVA 0x%x\n", exe_path,
                                 block.rva);
                    return false;
                }
                out.push_back(static_cast<std::uint8_t>(ch));
            }
            out.push_back(0);
        }
        if (pos != raw.size()) {
            std::fprintf(stderr, "%s: invalid string resource size at RVA 0x%x\n", exe_path, block.rva);
            return false;
        }
    }
    return true;
}

} // namespace

bool gex::load_retail_data_from_exe(const char *exe_path) {
    if (!exe_path || !*exe_path)
        return false;

    std::FILE *file = std::fopen(exe_path, "rb");
    if (!file) {
        std::perror(exe_path);
        return false;
    }

    // Retail PE .data section starts at VA 0x451000 / file offset 0x4f000.
    constexpr auto data_offset = [](std::uint32_t va) -> long {
        return static_cast<long>(0x4f000u + va - 0x451000u);
    };

    std::vector<std::uint8_t> strings;
    std::array<std::uint8_t, 0x457c38u - 0x4577b0u> level_dir{};
    std::array<std::uint8_t, 0x455caeu - 0x455c67u> demo_seq{};
    std::array<std::uint8_t, 0x4514acu - 0x451048u> sound_sizes{};

    const bool read_ok =
        extract_strings_from_exe(file, exe_path, strings) &&
        read_span(file, data_offset(0x4577b0u), level_dir.data(), level_dir.size(), exe_path) &&
        read_span(file, data_offset(0x455c67u), demo_seq.data(), demo_seq.size(), exe_path) &&
        read_span(file, data_offset(0x451048u), sound_sizes.data(), sound_sizes.size(), exe_path);

    const bool core_ok =
        read_ok &&
        load_retail_strings_from_bytes(strings.data(), strings.size(), exe_path) &&
        load_retail_level_data_from_bytes(level_dir.data(), level_dir.size(), exe_path) &&
        load_retail_demo_sequence_from_bytes(demo_seq.data(), demo_seq.size(), exe_path) &&
        load_retail_sound_sizes_from_bytes(sound_sizes.data(), sound_sizes.size(), exe_path);

    const bool tables_ok = core_ok && load_retail_tables_from_exe_file(file, exe_path);
    std::fclose(file);
    return tables_ok;
}
