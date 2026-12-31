#include "native_atlas.h"
#include "raw_page_kernel.h"

#include <algorithm>
#include <cstring>

namespace gex::jaguar {
namespace {
std::uint32_t word(const std::uint8_t *p) {
    return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | p[3];
}

std::uint16_t little_word(const std::uint8_t *p) {
    return std::uint16_t(p[0] | (unsigned(p[1]) << 8));
}

void read_words(const JaguarTexturePage &page, unsigned x, unsigned y, std::uint16_t *destination, unsigned count) {
    if (!page.words) {
        std::fill_n(destination, count, 0);
        return;
    }
    const auto *source = page.words + y * page.stride + x;
    if (page.flags & JAG_ROM_TEXTURE)
        for (unsigned i = 0; i < count; ++i)
            destination[i] = little_word(reinterpret_cast<const std::uint8_t *>(source + i));
    else if (page.flags & JAG_NATIVE_TEXTURE)
        for (unsigned i = 0; i < count; ++i)
            destination[i] = jag_native_word(source[i]);
    else
        std::copy_n(source, count, destination);
}

std::uint32_t mix(std::uint32_t value, std::uint32_t next) {
    return (((value << 5) | (value >> 27)) + next) ^ 0x9e3779b9u;
}

void mark_dirty(std::uint32_t *bits, unsigned first, unsigned last) {
    const unsigned begin = first / 32, end = last / 32;
    const auto left = ~std::uint32_t(0) << (first % 32);
    const auto right = ~std::uint32_t(0) >> (31 - last % 32);
    if (begin == end) {
        bits[begin] |= left & right;
    } else {
        bits[begin] |= left;
        for (unsigned i = begin + 1; i < end; ++i)
            bits[i] = ~std::uint32_t(0);
        bits[end] |= right;
    }
}
} // namespace

bool NativeAtlas::mount(RomFile file) {
    image_ = nullptr;
    count_ = 0;
    page_count_ = page_index_ = 0;
    invalidate({0, 0, 1024, 512});
    if (!file.data && !file.size)
        return true;
    if (!file.data || file.size < 32 || std::memcmp(file.data, "LGJOP004", 8))
        return false;
    const auto count = word(file.data + 8);
    if (!count || count > 4096 || word(file.data + 12) != file.size || file.size < 32 + count * 32 + 512)
        return false;
    const auto page_count = word(file.data + 16), page_index = word(file.data + 20);
    if (!page_count || page_count > 16384 || page_index > file.size || file.size - page_index != page_count * 8)
        return false;
    for (unsigned i = 24; i < 32; ++i)
        if (file.data[i])
            return false;
    for (unsigned i = 480; i < 512; ++i)
        if (file.data[32 + count * 32 + i])
            return false;
    std::uint32_t end = 32 + count * 32 + 512, previous_hash = 0;
    for (unsigned i = 0; i < count; ++i) {
        const auto *record = file.data + 32 + i * 32;
        const auto hash = word(record), source = word(record + 8), palette = word(record + 12);
        const auto pixels = word(record + 16), mask = word(record + 20), flags = word(record + 24);
        if ((i && hash < previous_hash) || (word(record + 4) & 0xff000000u) || source != end || source % 8 ||
            source > file.size || file.size - source < 1312 || palette != source + 256 || pixels != palette + 32 ||
            (flags & ~1u) || word(record + 28) > 15)
            return false;
        end = pixels + 1024;
        if (mask) {
            if (!(flags & 1) || mask != end || file.size - end < 256)
                return false;
            end += 256;
        }
        const unsigned view_size = end - pixels;
        if (file.size - end < view_size * 3)
            return false;
        end += view_size * 3;
        if (word(record + 28)) {
            if (file.size - end < 1024)
                return false;
            end += 1024;
        }
        previous_hash = hash;
    }
    if (page_index < end || (page_index - end) % 256)
        return false;
    const std::uint8_t *previous_page = nullptr;
    previous_hash = 0;
    for (unsigned i = 0; i < page_count; ++i) {
        const auto *entry = file.data + page_index + i * 8;
        const auto hash = word(entry), offset = word(entry + 4);
        if (offset >= end) {
            if (offset >= page_index || (offset - end) % 256)
                return false;
        } else {
            unsigned low = 0, high = count;
            while (low < high) {
                const auto middle = low + (high - low) / 2;
                if (word(file.data + 32 + middle * 32 + 8) < offset)
                    low = middle + 1;
                else
                    high = middle;
            }
            if (low == count || word(file.data + 32 + low * 32 + 8) != offset)
                return false;
        }
        const auto *page = file.data + offset;
        auto actual_hash = std::uint32_t(2166136261u);
        for (unsigned n = 0; n < 128; ++n)
            actual_hash = mix(actual_hash, little_word(page + n * 2));
        if (hash != actual_hash ||
            (i && (hash < previous_hash || (hash == previous_hash && std::memcmp(previous_page, page, 256) >= 0))))
            return false;
        previous_hash = hash;
        previous_page = page;
    }
    image_ = file.data;
    count_ = count;
    page_count_ = page_count;
    page_index_ = page_index;
    return true;
}

const std::uint8_t *NativeAtlas::resolve_page(const JaguarTexturePage &page) const {
    if (!page_count_ || !page.words || page.stride < 8 ||
        (page.flags != 0 && page.flags != JAG_ROM_TEXTURE && page.flags != JAG_NATIVE_TEXTURE))
        return nullptr;
    return resolve_ ? resolve_(page, image_, page_count_, page_index_)
                    : jag_resolve_page(&page, image_, page_count_, page_index_, nullptr);
}

const std::uint8_t *NativeAtlas::lookup(const std::uint16_t *words, std::uint32_t color) const {
    auto hash = std::uint32_t(2166136261u);
    for (unsigned i = 0; i < 144; ++i)
        hash = mix(hash, words[i]);
    hash = mix(hash, color);
    unsigned low = 0, high = count_;
    while (low < high) {
        const auto middle = low + (high - low) / 2;
        if (word(image_ + 32 + middle * 32) < hash)
            low = middle + 1;
        else
            high = middle;
    }
    for (unsigned i = low; i < count_; ++i) {
        const auto *record = image_ + 32 + i * 32;
        if (word(record) != hash)
            break;
        if (word(record + 4) != color)
            continue;
        const auto *source = image_ + word(record + 8);
        const auto *palette = image_ + word(record + 12);
        bool matches = true;
        for (unsigned n = 0; n < 128 && matches; ++n)
            matches = little_word(source + n * 2) == words[n];
        for (unsigned n = 0; n < 16 && matches; ++n)
            matches = little_word(palette + n * 2) == words[128 + n];
        if (matches)
            return record;
    }
    return nullptr;
}

bool NativeAtlas::sample(const JaguarDraw &draw, const JaguarTexturePage *pages, NativeBitmap &bitmap) {
    if (!count_ || draw.flags != JAG_TEXTURED || draw.opacity != 255 || ((draw.tpage >> 7) & 3) ||
        (draw.du_dx != 65536 && draw.du_dx != -65536) || (draw.dv_dy != 65536 && draw.dv_dy != -65536) || draw.dv_dx ||
        draw.du_dy || draw.width <= 0 || draw.height <= 0)
        return false;
    const unsigned u = (std::uint32_t(draw.u) >> 16) & 255, v = (std::uint32_t(draw.v) >> 16) & 255;
    const unsigned flip_x = draw.du_dx < 0, flip_y = draw.dv_dy < 0;
    const unsigned column = (u & 31) ^ (flip_x ? 31 : 0), row = (v & 15) ^ (flip_y ? 15 : 0);
    // Phrase padding is safe only where the viewport clips every added texel.
    const unsigned left_pad = draw.x == 0 ? column % 16 : 0;
    const unsigned right_pad = draw.x + draw.width == 320 ? (16 - ((column + draw.width) % 16)) % 16 : 0;
    const unsigned native_column = column - left_pad, native_width = draw.width + left_pad + right_pad;
    if (native_column % 4 || native_width % 4 || native_column + native_width > 32 || row + draw.height > 16)
        return false;
    invalidate_pending();
    const unsigned x = (draw.tpage & 15) * 64 + u / 4, y = (draw.tpage & 16) * 16 + v;
    const unsigned page_index = (y >> 4) * JAG_PAGE_COLUMNS + (x >> 3);
    const unsigned color = (unsigned(draw.red) << 16) | (unsigned(draw.green) << 8) | draw.blue;
    auto key = mix(mix(page_index, draw.clut), color);
    key ^= key >> 16;
    key *= 0x9e3779b9u;
    key ^= key >> 16;
    if (!++age_) {
        invalidate({0, 0, 1024, 512});
        age_ = 1;
    }
    Entry *entry = nullptr, *oldest = cache_[key & 127];
    for (unsigned choice = 0; choice < 2 && !entry; ++choice) {
        const unsigned bucket = (choice ? key >> 7 : key) & 127;
        if (choice && bucket == (key & 127))
            break;
        for (auto &candidate : cache_[bucket]) {
            if (candidate.age && (candidate.page_flags & page_mask) == page_index && candidate.clut == draw.clut &&
                (candidate.color & 0xffffffu) == color) {
                entry = &candidate;
                break;
            }
            if (candidate.age < oldest->age)
                oldest = &candidate;
        }
    }
    if (!entry) {
        ++misses_;
        std::uint16_t words[144];
        const auto &page = pages[page_index];
        for (unsigned py = 0; py < 16; ++py)
            read_words(page, 0, py, words + py * 8, 8);
        for (unsigned i = 0; i < 16; i += 8) {
            const unsigned cx = (draw.clut & 63) * 16 + i, cy = (draw.clut >> 6) & 511;
            read_words(pages[(cy >> 4) * JAG_PAGE_COLUMNS + (cx >> 3)], cx & 7, cy & 15, words + 128 + i, 8);
        }
        const auto *record = lookup(words, color);
        auto flags = static_cast<std::uint16_t>(page_index);
        const std::uint8_t *pixels = nullptr;
        if (record) {
            pixels = image_ + word(record + 16);
            if (word(record + 20))
                flags |= mask_flag;
            if (word(record + 24) & 1)
                flags |= transparent_flag;
        }
        entry = oldest;
        *entry = {flags, draw.clut, color | (record ? word(record + 28) << 24 : 0), pixels, age_};
    } else {
        ++hits_;
    }
    entry->age = age_;
    if (!entry->pixels)
        return false;
    const bool masked = (entry->page_flags & mask_flag) != 0;
    if ((entry->color >> 24) && !(native_column % 16) && !(native_width % 16)) {
        bitmap.pixels =
            entry->pixels + (masked ? 1280 : 1024) * 4 + (flip_x + flip_y * 2) * 256 + row * 16 + native_column / 2;
        bitmap.black_mask = nullptr;
        bitmap.stride = 2;
        bitmap.depth = 2;
        bitmap.bank = static_cast<std::uint8_t>((entry->color >> 24) - 1);
        bitmap.transparent = (entry->page_flags & transparent_flag) != 0;
        bitmap.left_pad = static_cast<std::uint8_t>(left_pad);
        bitmap.right_pad = static_cast<std::uint8_t>(right_pad);
        return true;
    }
    const auto *pixels = entry->pixels + (flip_x + flip_y * 2) * (masked ? 1280 : 1024);
    const auto *mask = masked ? pixels + 1024 : nullptr;
    if (mask && (native_column % 16 || native_width % 16)) {
        for (unsigned y = row; y < row + draw.height; ++y)
            for (unsigned x = native_column; x < native_column + native_width; ++x)
                if (mask[y * 16 + x / 2] & (0xf0u >> ((x & 1) * 4)))
                    return false;
        mask = nullptr;
    }
    bitmap.pixels = pixels + (row * 32 + native_column) * 2;
    bitmap.black_mask = mask ? mask + row * 16 + native_column / 2 : nullptr;
    bitmap.stride = 8;
    bitmap.depth = 4;
    bitmap.transparent = (entry->page_flags & transparent_flag) != 0;
    bitmap.left_pad = static_cast<std::uint8_t>(left_pad);
    bitmap.right_pad = static_cast<std::uint8_t>(right_pad);
    return true;
}

void NativeAtlas::invalidate(Rect16 rect) {
    const int left = std::max<int>(rect.x, 0), top = std::max<int>(rect.y, 0);
    const int right = std::min<int>(rect.x + rect.w, 1024), bottom = std::min<int>(rect.y + rect.h, 512);
    if (left >= right || top >= bottom)
        return;
    if (!left && !top && right == 1024 && bottom == 512) {
        for (auto &set : cache_)
            for (auto &entry : set)
                entry.age = 0;
        if (dirty_) {
            std::memset(dirty_pages_, 0, sizeof(dirty_pages_));
            std::memset(dirty_palettes_, 0, sizeof(dirty_palettes_));
            dirty_ = false;
        }
        return;
    }
    // Page-sized pixel dependencies and one-row CLUT dependencies need different grids.
    for (int y = top / 16; y <= (bottom - 1) / 16; ++y)
        mark_dirty(dirty_pages_, y * JAG_PAGE_COLUMNS + left / 8, y * JAG_PAGE_COLUMNS + (right - 1) / 8);
    for (int y = top; y < bottom; ++y)
        mark_dirty(dirty_palettes_, y * 64 + left / 16, y * 64 + (right - 1) / 16);
    dirty_ = true;
}

void NativeAtlas::invalidate_pending() {
    if (!dirty_)
        return;
    for (auto &set : cache_)
        for (auto &entry : set) {
            if (!entry.age)
                continue;
            const unsigned page = entry.page_flags & page_mask;
            const unsigned clut = entry.clut & 0x7fff;
            if ((dirty_pages_[page / 32] & (1u << (page % 32))) || (dirty_palettes_[clut / 32] & (1u << (clut % 32))))
                entry.age = 0;
        }
    std::memset(dirty_pages_, 0, sizeof(dirty_pages_));
    std::memset(dirty_palettes_, 0, sizeof(dirty_palettes_));
    dirty_ = false;
}
} // namespace gex::jaguar
