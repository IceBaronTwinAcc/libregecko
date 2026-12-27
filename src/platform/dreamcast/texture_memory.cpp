#include "texture_memory.h"

#include "gex/engine/archive_file.h"

#include <algorithm>
#include <cstring>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace gex::dc {

namespace {
unsigned spread(unsigned value) {
    value = (value | (value << 4)) & 0x0f0fu;
    value = (value | (value << 2)) & 0x3333u;
    return (value | (value << 1)) & 0x5555u;
}
} // namespace

TextureBlockMask sampled_texture_blocks(const std::uint16_t *u, const std::uint16_t *v) {
    unsigned x0 = 15, x1 = 0, y0 = 15, y1 = 0;
    for (unsigned i = 0; i < 4; ++i) {
        const auto x = std::min<unsigned>(255, u[i]) / 16;
        const auto y = std::min<unsigned>(255, v[i]) / 16;
        x0 = std::min(x0, x);
        x1 = std::max(x1, x);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y);
    }
    TextureBlockMask blocks{};
    const std::uint64_t row = (0xffffu << x0) & (0xffffu >> (15 - x1));
    for (unsigned y = y0; y <= y1; ++y)
        blocks[y / 4] |= row << ((y & 3) * 16);
    return blocks;
}

NativeTextureMemory::~NativeTextureMemory() {
    for (void *page : pages_)
        if (page)
            storage_.release(page);
}

std::size_t NativeTextureMemory::word_byte_offset(unsigned x, unsigned y) {
    return (spread(y) | (spread(x * 4u) << 1)) >> 1;
}

void *NativeTextureMemory::ensure_page(int x, int y) {
    auto &result = pages_[y * 16 + x];
    if (!result) {
        result = storage_.allocate(page_bytes);
        if (result) {
            alignas(32) const std::uint8_t zero[block_bytes]{};
            auto *destination = static_cast<std::uint8_t *>(result);
            for (std::size_t offset = 0; offset < page_bytes; offset += block_bytes)
                storage_.write(destination + offset, zero, block_bytes);
        }
    }
    return result;
}

std::uint16_t NativeTextureMemory::word(int x, int y) const {
    if (x < 0 || x >= width || y < 0 || y >= height)
        return 0;
    const auto *source = static_cast<const std::uint8_t *>(page(x / 64, y / 256));
    if (!source)
        return 0;
    const std::size_t offset = word_byte_offset(x & 63, y & 255);
    // A logical word occupies four nibbles in two aligned PVR words.
    const auto *pair = reinterpret_cast<const volatile std::uint32_t *>(source + (offset & ~std::size_t{3}));
    const std::uint32_t lo = pair[0], hi = pair[1];
    const unsigned shift = (y & 1) * 4 + (offset & 3) * 8;
    return static_cast<std::uint16_t>(((lo >> shift) & 15u) | (((lo >> (shift + 8)) & 15u) << 4) |
                                      (((hi >> shift) & 15u) << 8) | (((hi >> (shift + 8)) & 15u) << 12));
}

void NativeTextureMemory::read_indexed8_block(int page_x, int page_y, int bx, int by, std::uint8_t *out) const {
    std::uint16_t words[8 * 16];
    read_words(page_x * 64 + bx * 8, page_y * 256 + by * 16, 8, 16, words, 8);
    for (unsigned y = 0; y < 16; ++y)
        for (unsigned x = 0; x < 16; ++x)
            out[spread(y) | (spread(x) << 1)] = static_cast<std::uint8_t>(words[y * 8 + x / 2] >> ((x & 1) * 8));
}

void NativeTextureMemory::read_argb1555_block(int page_x, int page_y, int bx, int by, std::uint16_t *out) const {
    std::uint16_t words[16 * 16];
    read_words(page_x * 64 + bx * 16, page_y * 256 + by * 16, 16, 16, words, 16);
    for (unsigned y = 0; y < 16; ++y)
        for (unsigned x = 0; x < 16; ++x)
            out[spread(y) | (spread(x) << 1)] = ps1_to_argb1555(words[y * 16 + x]);
}

unsigned NativeTextureMemory::update_view(int mode, int page_x, int page_y, void *destination, TextureBlockMask &dirty,
                                          const TextureBlockMask &needed) const {
    alignas(32) std::uint16_t block[256];
    const unsigned bytes = mode == 1 ? 256u : 512u;
    unsigned updated = 0;
    for (unsigned word = 0; word < needed.size(); ++word) {
        std::uint64_t remaining = dirty[word] & needed[word];
        while (remaining) {
#ifdef _MSC_VER
            unsigned long bit;
            _BitScanForward64(&bit, remaining);
#else
            const unsigned bit = __builtin_ctzll(remaining);
#endif
            remaining &= remaining - 1;
            const unsigned index = word * 64 + bit;
            const unsigned x = index & 15, y = index >> 4;
            if (mode == 1)
                read_indexed8_block(page_x, page_y, x, y, reinterpret_cast<std::uint8_t *>(block));
            else
                read_argb1555_block(page_x, page_y, x, y, block);
            const unsigned offset = (spread(y) | (spread(x) << 1)) * bytes;
            storage_.write(static_cast<std::uint8_t *>(destination) + offset, block, bytes);
            ++updated;
        }
        dirty[word] &= ~needed[word];
    }
    return updated;
}

void NativeTextureMemory::read_words(int x, int y, int w, int h, std::uint16_t *out, int pitch) const {
    for (int by = y / 16; by <= (y + h - 1) / 16; ++by) {
        for (int bx = x / 4; bx <= (x + w - 1) / 4; ++bx) {
            const auto *source = bx >= 0 && bx < width / 4 && by >= 0 && by < height / 16
                                     ? static_cast<const std::uint8_t *>(page(bx / 16, by / 16))
                                     : nullptr;
            alignas(32) std::uint8_t block[block_bytes]{};
            if (source)
                std::memcpy(block, source + word_byte_offset((bx & 15) * 4, (by & 15) * 16), block_bytes);
            for (int row = std::max(y, by * 16); row < std::min(y + h, (by + 1) * 16); ++row) {
                for (int col = std::max(x, bx * 4); col < std::min(x + w, (bx + 1) * 4); ++col) {
                    if (col >= width || row >= height) {
                        out[(row - y) * pitch + col - x] = 0;
                        continue;
                    }
                    const auto offset = word_byte_offset(col & 3, row & 15);
                    const unsigned shift = (row & 1) * 4;
                    out[(row - y) * pitch + col - x] = static_cast<std::uint16_t>(
                        ((block[offset] >> shift) & 15u) | (((block[offset + 1] >> shift) & 15u) << 4) |
                        (((block[offset + 4] >> shift) & 15u) << 8) | (((block[offset + 5] >> shift) & 15u) << 12));
                }
            }
        }
    }
}

bool NativeTextureMemory::upload(Rect16 rect, const void *pixels, VramPixelEncoding encoding, bool &changed) {
    changed = false;
    if (rect.x < 0 || rect.y < 0 || rect.w < 0 || rect.h < 0 || rect.x + rect.w > width || rect.y + rect.h > height ||
        (encoding != VramPixelEncoding::native && encoding != VramPixelEncoding::little_endian))
        return false;
    if (!rect.w || !rect.h)
        return true;
    if (!pixels)
        return false;
    // Cached palettes are exact word copies, so duplicates need no GPU readback.
    if (rect.h == 1 && (rect.w == 16 || rect.w == 256)) {
        const auto key = static_cast<std::uint32_t>(rect.y * width + rect.x) * 2u + (rect.w == 256 ? 1u : 0u);
        const auto found = palettes_.find(key);
        if (found != palettes_.end()) {
            const auto *source = static_cast<const std::uint8_t *>(pixels);
            bool equal = true;
            if (encoding == VramPixelEncoding::native) {
                equal = std::memcmp(found->second.data(), source, rect.w * sizeof(std::uint16_t)) == 0;
            } else {
                for (int i = 0; i < rect.w; ++i) {
                    if (found->second[i] != gex::archive_half(source + i * 2)) {
                        equal = false;
                        break;
                    }
                }
            }
            if (equal)
                return true;
        }
    }
    // Allocate before modifying any pixels so allocation failure cannot leave a partial upload.
    const int right = rect.x + rect.w, bottom = rect.y + rect.h;
    for (int py = rect.y / 256; py <= (bottom - 1) / 256; ++py)
        for (int px = rect.x / 64; px <= (right - 1) / 64; ++px)
            if (!ensure_page(px, py))
                return false;

    const auto *source = static_cast<const std::uint8_t *>(pixels);
    for (int by = rect.y / 16; by <= (bottom - 1) / 16; ++by) {
        for (int bx = rect.x / 4; bx <= (right - 1) / 4; ++bx) {
            auto *destination = static_cast<std::uint8_t *>(page(bx / 16, by / 16));
            const std::size_t block_offset = word_byte_offset((bx & 15) * 4, (by & 15) * 16);
            destination += block_offset;
            if (rect.x <= bx * 4 && right >= bx * 4 + 4 && rect.y <= by * 16 && bottom >= by * 16 + 16) {
                // A complete Morton block needs no per-nibble read/modify/write.
                alignas(32) std::uint8_t block[block_bytes];
                for (int y = 0; y < 16; y += 2) {
                    const auto *input_row =
                        source + (static_cast<std::size_t>(by * 16 + y - rect.y) * rect.w + bx * 4 - rect.x) * 2u;
                    for (int x = 0; x < 4; ++x) {
                        const auto *input = input_row + x * 2;
                        std::uint16_t top, bottom_row;
                        if (encoding == VramPixelEncoding::little_endian) {
                            top = gex::archive_half(input);
                            bottom_row = gex::archive_half(input + rect.w * 2);
                        } else {
                            std::memcpy(&top, input, sizeof(top));
                            std::memcpy(&bottom_row, input + rect.w * 2, sizeof(bottom_row));
                        }
                        const auto offset = word_byte_offset(x, y);
                        block[offset] = static_cast<std::uint8_t>((top & 15u) | ((bottom_row & 15u) << 4));
                        block[offset + 1] = static_cast<std::uint8_t>(((top >> 4) & 15u) | (bottom_row & 0xf0u));
                        block[offset + 4] = static_cast<std::uint8_t>(((top >> 8) & 15u) | ((bottom_row >> 4) & 0xf0u));
                        block[offset + 5] = static_cast<std::uint8_t>((top >> 12) | ((bottom_row >> 8) & 0xf0u));
                    }
                }
                if (std::memcmp(block, destination, block_bytes) != 0) {
                    if (!changed)
                        storage_.prepare_write(rect);
                    storage_.write(destination, block, block_bytes);
                    changed = true;
                }
                continue;
            }
            // One aligned bus pair holds a logical word from four consecutive rows.
            for (int y = std::max<int>(rect.y, by * 16) & ~3; y < std::min(bottom, (by + 1) * 16); y += 4) {
                for (int x = std::max<int>(rect.x, bx * 4); x < std::min(right, (bx + 1) * 4); ++x) {
                    auto *target = destination + word_byte_offset(x & 3, y & 15);
                    const auto *pair = reinterpret_cast<const volatile std::uint32_t *>(target);
                    const std::uint32_t lo = pair[0], hi = pair[1];
                    std::uint32_t next_lo = lo, next_hi = hi;
                    for (int row = std::max<int>(rect.y, y); row < std::min(bottom, y + 4); ++row) {
                        const auto *input =
                            source + (static_cast<std::size_t>(row - rect.y) * rect.w + x - rect.x) * 2u;
                        std::uint16_t value;
                        if (encoding == VramPixelEncoding::little_endian)
                            value = gex::archive_half(input);
                        else
                            std::memcpy(&value, input, sizeof(value));
                        const unsigned shift = (row & 1) * 4 + (row & 2) * 8;
                        const std::uint32_t mask = 0x0f0fu << shift;
                        next_lo = (next_lo & ~mask) | (((value & 15u) | ((value & 0x00f0u) << 4)) << shift);
                        next_hi = (next_hi & ~mask) | ((((value >> 8) & 15u) | ((value >> 4) & 0x0f00u)) << shift);
                    }
                    if (lo != next_lo || hi != next_hi) {
                        if (!changed)
                            storage_.prepare_write(rect);
                        storage_.write_pair(target, next_lo, next_hi);
                        changed = true;
                    }
                }
            }
        }
    }
    if (changed)
        update_palettes(rect, pixels, encoding);
    return true;
}

const std::uint16_t *NativeTextureMemory::palette(std::uint32_t offset, unsigned count) {
    const std::uint32_t key = offset * 2u + (count == 256 ? 1u : 0u);
    auto &colors = palettes_[key];
    if (colors.empty()) {
        colors.resize(count);
        for (unsigned i = 0; i < count; ++i) {
            const auto address = offset + i;
            colors[i] = word(address % width, address / width);
        }
    }
    return colors.data();
}

void NativeTextureMemory::update_palettes(Rect16 rect, const void *pixels, VramPixelEncoding encoding) {
    for (auto &entry : palettes_) {
        const auto first = entry.first / 2u;
        const auto last = first + static_cast<std::uint32_t>(entry.second.size());
        const int first_row = std::max<int>(rect.y, first / width);
        const int last_row = std::min<int>(rect.y + rect.h - 1, (last - 1) / width);
        for (int y = first_row; y <= last_row; ++y) {
            const auto row = static_cast<std::uint32_t>(y * width + rect.x);
            const auto start = std::max(first, row);
            const auto end = std::min(last, row + rect.w);
            if (start >= end)
                continue;
            const auto *source = static_cast<const std::uint8_t *>(pixels) + ((y - rect.y) * rect.w + start - row) * 2u;
            auto *destination = entry.second.data() + start - first;
            if (encoding == VramPixelEncoding::native) {
                std::memcpy(destination, source, (end - start) * sizeof(std::uint16_t));
            } else {
                for (unsigned i = 0; i < end - start; ++i)
                    destination[i] = gex::archive_half(source + i * 2);
            }
        }
    }
}

} // namespace gex::dc
