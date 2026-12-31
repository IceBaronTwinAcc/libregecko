#include "texture_memory.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace gex::jaguar {
namespace {
RomReadCache read_cache;

std::uint16_t word_at(const JaguarTexturePage &page, unsigned x, unsigned y) {
    if (!page.words)
        return 0;
    const auto *word = page.words + y * page.stride + x;
    if (page.flags & JAG_ROM_TEXTURE) {
        const auto *bytes = reinterpret_cast<const std::uint8_t *>(word);
        return static_cast<std::uint16_t>(bytes[0] | (std::uint16_t(bytes[1]) << 8));
    }
    return page.flags & JAG_NATIVE_TEXTURE ? jag_native_word(*word) : *word;
}
} // namespace

RomReadCache &rom_reads() {
    return read_cache;
}

void RomReadCache::map(const void *source, std::uint32_t size) {
    mapped_ = {reinterpret_cast<std::uintptr_t>(source), static_cast<const std::uint8_t *>(source), size};
}

void RomReadCache::remember(const void *destination, const void *source, std::uint32_t size) {
    if (!size)
        return;
    const auto address = reinterpret_cast<std::uintptr_t>(destination);
    auto &previous = reads_[(next_ + 127) % 128];
    if (previous.size && previous.destination + previous.size == address && previous.source + previous.size == source &&
        size <= UINT32_MAX - previous.size) {
        previous.size += size;
        return;
    }
    reads_[next_] = {address, static_cast<const std::uint8_t *>(source), size};
    next_ = (next_ + 1) % 128;
}

const std::uint8_t *RomReadCache::find(const void *pixels, std::uint32_t size) const {
    const auto address = reinterpret_cast<std::uintptr_t>(pixels);
    if (mapped_.size && address >= mapped_.destination && address - mapped_.destination <= mapped_.size &&
        size <= mapped_.size - (address - mapped_.destination))
        return static_cast<const std::uint8_t *>(pixels);
    for (unsigned i = 0; i < 128; ++i) {
        const auto &read = reads_[(next_ + 127 - i) % 128];
        if (!read.size || address < read.destination || address - read.destination > read.size)
            continue;
        const auto offset = static_cast<std::uint32_t>(address - read.destination);
        if (size <= read.size - offset) {
            const auto *source = read.source + offset;
            // Read buffers can be reused or modified after I/O: provenance alone is insufficient.
            if (std::memcmp(pixels, source, size) == 0)
                return source;
        }
    }
    return nullptr;
}

bool TextureMemory::upload(Rect16 rect, const void *pixels, VramPixelEncoding encoding, const RomReadCache &reads) {
    if (!pixels || rect.x < 0 || rect.y < 0 || rect.w < 0 || rect.h < 0 || rect.x + rect.w > 1024 ||
        rect.y + rect.h > 512 ||
        (encoding != VramPixelEncoding::native && encoding != VramPixelEncoding::little_endian))
        return false;
    if (!rect.w || !rect.h)
        return true;
    const auto *source = static_cast<const std::uint8_t *>(pixels);
    for (int py = rect.y >> JAG_PAGE_Y_SHIFT; py <= (rect.y + rect.h - 1) >> JAG_PAGE_Y_SHIFT; ++py) {
        for (int px = rect.x >> JAG_PAGE_X_SHIFT; px <= (rect.x + rect.w - 1) >> JAG_PAGE_X_SHIFT; ++px) {
            auto &page = pages_[py * JAG_PAGE_COLUMNS + px];
            const unsigned index = py * JAG_PAGE_COLUMNS + px;
            const bool pinned = (protected_[index / 32] & (1u << (index % 32))) != 0;
            const int x0 = px * JAG_PAGE_WIDTH, y0 = py * JAG_PAGE_HEIGHT;
            const int left = std::max<int>(rect.x, x0), top = std::max<int>(rect.y, y0);
            const int right = std::min<int>(rect.x + rect.w, x0 + JAG_PAGE_WIDTH);
            const int bottom = std::min<int>(rect.y + rect.h, y0 + JAG_PAGE_HEIGHT);
            const bool complete =
                left == x0 && top == y0 && right == x0 + JAG_PAGE_WIDTH && bottom == y0 + JAG_PAGE_HEIGHT;
            if (complete) {
                const auto *first = source + ((top - rect.y) * rect.w + left - rect.x) * 2;
                const std::uint8_t *rom = nullptr;
                unsigned stride = rect.w;
                if (encoding == VramPixelEncoding::little_endian) {
                    const unsigned span = ((JAG_PAGE_HEIGHT - 1) * rect.w + JAG_PAGE_WIDTH) * 2;
                    rom = reads.find(first, span);
                }
                if ((!rom || (reinterpret_cast<std::uintptr_t>(rom) & 1)) && resolve_) {
                    const JaguarTexturePage input{
                        reinterpret_cast<std::uint16_t *>(const_cast<std::uint8_t *>(first)),
                        static_cast<std::uint16_t>(rect.w),
                        static_cast<std::uint16_t>(encoding == VramPixelEncoding::little_endian ? JAG_ROM_TEXTURE : 0)};
                    rom = resolve_(input);
                    stride = JAG_PAGE_WIDTH;
                }
                if (rom && !(reinterpret_cast<std::uintptr_t>(rom) & 1)) {
                    if (page.words && !(page.flags & JAG_ROM_TEXTURE)) {
                        if (pinned) {
                            auto *retired = static_cast<Retired *>(std::malloc(sizeof(Retired)));
                            if (!retired)
                                return false;
                            *retired = {page.words, retired_};
                            retired_ = retired;
                        } else {
                            std::free(page.words);
                        }
                    }
                    page = {reinterpret_cast<std::uint16_t *>(const_cast<std::uint8_t *>(rom)),
                            static_cast<std::uint16_t>(stride), JAG_ROM_TEXTURE};
                    protected_[index / 32] &= ~(1u << (index % 32));
                    continue;
                }
            }
            if (page.words && !(page.flags & JAG_ROM_TEXTURE) && pinned) {
                auto *replacement = static_cast<std::uint16_t *>(std::malloc(JAG_PAGE_PIXELS * 2));
                auto *retired = static_cast<Retired *>(std::malloc(sizeof(Retired)));
                if (!replacement || !retired) {
                    std::free(replacement);
                    std::free(retired);
                    return false;
                }
                std::memcpy(replacement, page.words, JAG_PAGE_PIXELS * 2);
                *retired = {page.words, retired_};
                retired_ = retired;
                page.words = replacement;
                protected_[index / 32] &= ~(1u << (index % 32));
            }
            if (!page.words || (page.flags & JAG_ROM_TEXTURE)) {
                auto *words = static_cast<std::uint16_t *>(std::calloc(JAG_PAGE_PIXELS, sizeof(std::uint16_t)));
                if (!words)
                    return false;
                if (page.words) {
                    if (transfer_ && (page.flags & JAG_ROM_TEXTURE))
                        transfer_(words, page.words, JAG_PAGE_WIDTH, JAG_PAGE_HEIGHT, JAG_PAGE_WIDTH, page.stride,
                                  VramPixelEncoding::little_endian);
                    else
                        for (unsigned y = 0; y < JAG_PAGE_HEIGHT; ++y)
                            for (unsigned x = 0; x < JAG_PAGE_WIDTH; ++x)
                                words[y * JAG_PAGE_WIDTH + x] = jag_encode_word(word_at(page, x, y));
                }
                page = {words, JAG_PAGE_WIDTH, JAG_NATIVE_TEXTURE};
            }
            if (transfer_) {
                transfer_(page.words + (top - y0) * JAG_PAGE_WIDTH + left - x0,
                          source + ((top - rect.y) * rect.w + left - rect.x) * 2, right - left, bottom - top,
                          JAG_PAGE_WIDTH, rect.w, encoding);
            } else {
                for (int y = top; y < bottom; ++y) {
                    for (int x = left; x < right; ++x) {
                        const auto *bytes = source + ((y - rect.y) * rect.w + x - rect.x) * 2;
                        std::uint16_t word;
                        if (encoding == VramPixelEncoding::little_endian)
                            word = static_cast<std::uint16_t>(bytes[0] | (std::uint16_t(bytes[1]) << 8));
                        else
                            std::memcpy(&word, bytes, sizeof(word));
                        page.words[(y - y0) * JAG_PAGE_WIDTH + x - x0] = jag_encode_word(word);
                    }
                }
            }
            if (!complete && resolve_) {
                if (const auto *rom = resolve_(page); rom && !(reinterpret_cast<std::uintptr_t>(rom) & 1)) {
                    std::free(page.words);
                    page = {reinterpret_cast<std::uint16_t *>(const_cast<std::uint8_t *>(rom)), JAG_PAGE_WIDTH,
                            JAG_ROM_TEXTURE};
                }
            }
        }
    }
    return true;
}

void TextureMemory::reset() {
    const std::uint32_t empty[JAG_PAGE_COUNT / 32]{};
    finish_frame(empty);
    for (unsigned i = 0; i < JAG_PAGE_COUNT; ++i) {
        if (!(pages_[i].flags & JAG_ROM_TEXTURE))
            std::free(pages_[i].words);
        pages_[i] = {};
    }
}

void TextureMemory::finish_frame(const std::uint32_t *protected_pages) {
    while (retired_) {
        auto *next = retired_->next;
        std::free(retired_->words);
        std::free(retired_);
        retired_ = next;
    }
    std::memcpy(protected_, protected_pages, sizeof(protected_));
}

std::size_t TextureMemory::ram_bytes() const {
    std::size_t bytes = 0;
    for (unsigned i = 0; i < JAG_PAGE_COUNT; ++i)
        if (pages_[i].words && !(pages_[i].flags & JAG_ROM_TEXTURE))
            bytes += JAG_PAGE_PIXELS * sizeof(std::uint16_t);
    return bytes;
}

std::size_t TextureMemory::rom_bytes() const {
    std::size_t bytes = 0;
    for (unsigned i = 0; i < JAG_PAGE_COUNT; ++i)
        if (pages_[i].flags & JAG_ROM_TEXTURE)
            bytes += JAG_PAGE_PIXELS * sizeof(std::uint16_t);
    return bytes;
}
} // namespace gex::jaguar
