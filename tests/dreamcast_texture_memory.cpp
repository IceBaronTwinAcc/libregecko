#include "../src/platform/dreamcast/texture_memory.h"
#include "../src/platform/dreamcast/texture_read_set.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

namespace {
using gex::dc::NativeTextureMemory;

void *allocate_aligned(std::size_t size) {
    return ::operator new(size, std::align_val_t{32}, std::nothrow);
}

void release_aligned(void *page) {
    ::operator delete(page, std::align_val_t{32});
}

struct Storage final : NativeTextureMemory::Storage {
    unsigned allocations = 0, releases = 0, writes = 0;
    unsigned fail_after = 32;
    void *allocate(std::size_t size) override {
        if (allocations >= fail_after)
            return nullptr;
        ++allocations;
        return allocate_aligned(size);
    }
    void release(void *page) override {
        ++releases;
        release_aligned(page);
    }
    void prepare_write(Rect16) override {}
    void write(void *destination, const void *source, std::size_t size) override {
        if ((reinterpret_cast<std::uintptr_t>(destination) | reinterpret_cast<std::uintptr_t>(source) | size) & 31u)
            std::abort();
        ++writes;
        std::memcpy(destination, source, size);
    }
    void write_pair(void *destination, std::uint32_t first, std::uint32_t second) override {
        if (reinterpret_cast<std::uintptr_t>(destination) & 3u)
            std::abort();
        ++writes;
        const std::uint32_t words[]{first, second};
        std::memcpy(destination, words, sizeof(words));
    }
};

unsigned morton(unsigned x, unsigned y) {
    unsigned result = 0;
    for (unsigned bit = 0; bit < 8; ++bit)
        result |= ((y >> bit) & 1u) << (bit * 2) | ((x >> bit) & 1u) << (bit * 2 + 1);
    return result;
}

bool test_native_layout_and_lifetime() {
    Storage storage;
    {
        NativeTextureMemory memory(storage);
        std::vector<std::uint16_t> reference(1024 * 512);
        std::vector<std::uint8_t> pixels(1024 * 512 * 2 + 1);
        for (unsigned y = 0; y < 512; ++y) {
            for (unsigned x = 0; x < 1024; ++x) {
                const auto color = static_cast<std::uint16_t>((x * 137 + y * 719) ^ (x * y * 17));
                const unsigned address = y * 1024 + x;
                reference[address] = color;
                pixels[1 + address * 2] = color & 255;
                pixels[2 + address * 2] = color >> 8;
            }
        }
        bool changed;
        if (!memory.upload({0, 0, 1024, 512}, pixels.data() + 1, VramPixelEncoding::little_endian, changed) ||
            !changed || storage.allocations != 32)
            return false;
        // Destroy the upload source: no resident texture may depend on its lifetime.
        pixels.clear();
        pixels.shrink_to_fit();
        const auto writes = storage.writes;
        if (!memory.upload({0, 0, 1024, 512}, reference.data(), VramPixelEncoding::native, changed) || changed ||
            storage.writes != writes)
            return false;
        for (int y = 0; y < 512; ++y) {
            for (int x = 0; x < 1024; ++x) {
                const auto expected = reference[y * 1024 + x];
                if (memory.word(x, y) != expected)
                    return false;
                const auto *page = static_cast<const std::uint8_t *>(memory.page(x / 64, y / 256));
                for (unsigned n = 0; n < 4; ++n) {
                    const unsigned pixel = morton((x % 64) * 4 + n, y % 256);
                    if (((page[pixel / 2] >> ((pixel & 1) * 4)) & 15u) != ((expected >> (n * 4)) & 15u))
                        return false;
                }
            }
        }
        // Derived views must be reconstructible after eviction, including pages
        // whose 8-/15-bit interpretation extends beyond the logical right edge.
        for (int py = 0; py < 2; ++py) {
            for (int px = 0; px < 16; ++px) {
                for (int by = 0; by < 16; ++by) {
                    for (int bx = 0; bx < 16; ++bx) {
                        std::uint8_t indexed[256];
                        std::uint16_t direct[256];
                        memory.read_indexed8_block(px, py, bx, by, indexed);
                        memory.read_argb1555_block(px, py, bx, by, direct);
                        for (unsigned y = 0; y < 16; ++y) {
                            for (unsigned x = 0; x < 16; ++x) {
                                const auto row = (py * 256 + by * 16 + y) * 1024;
                                const auto ix = px * 64 + bx * 8 + x / 2;
                                const auto dx = px * 64 + bx * 16 + x;
                                const unsigned value = ix < 1024 ? (reference[row + ix] >> ((x & 1) * 8)) & 255 : 0;
                                const auto color = dx < 1024 ? reference[row + dx] : 0;
                                const unsigned expected_color =
                                    color == 0 ? 0
                                               : 0x8000 | ((color & 31) << 10) | (color & 0x3e0) | ((color >> 10) & 31);
                                if (indexed[morton(x, y)] != value || direct[morton(x, y)] != expected_color)
                                    return false;
                            }
                        }
                    }
                }
            }
        }
        std::vector<std::uint16_t> block(20 * 35);
        memory.read_words(61, 249, 20, 35, block.data(), 20);
        for (int y = 0; y < 35; ++y)
            for (int x = 0; x < 20; ++x)
                if (block[y * 20 + x] != reference[(249 + y) * 1024 + 61 + x])
                    return false;
        for (auto &value : block)
            value ^= 0x5a5a;
        if (!memory.upload({61, 249, 20, 35}, block.data(), VramPixelEncoding::native, changed) || !changed)
            return false;
        for (int y = 248; y < 285; ++y)
            for (int x = 60; x < 82; ++x) {
                const auto expected =
                    x >= 61 && x < 81 && y >= 249 && y < 284 ? block[(y - 249) * 20 + x - 61] : reference[y * 1024 + x];
                if (memory.word(x, y) != expected)
                    return false;
            }
        std::uint16_t edge[16]{};
        memory.read_words(1020, 510, 8, 2, edge, 8);
        for (int y = 0; y < 2; ++y)
            for (int x = 0; x < 8; ++x)
                if (edge[y * 8 + x] != (x < 4 ? reference[(510 + y) * 1024 + 1020 + x] : 0))
                    return false;
    }
    return storage.releases == storage.allocations;
}

bool test_partial_uploads_and_palettes() {
    Storage storage;
    NativeTextureMemory memory(storage);
    std::array<std::uint16_t, 9> first{{0x1234, 0x5678, 0x9abc, 0xdef0, 0x1122, 0x3344, 0x5566, 0x7788, 0x99aa}};
    bool changed;
    const Rect16 rect{63, 255, 3, 3};
    if (!memory.upload(rect, first.data(), VramPixelEncoding::native, changed) || !changed)
        return false;
    const auto writes = storage.writes;
    if (!memory.upload(rect, first.data(), VramPixelEncoding::native, changed) || changed || storage.writes != writes)
        return false;
    if (memory.word(62, 255) != 0 || memory.word(66, 256) != 0 || memory.word(64, 254) != 0)
        return false;
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 3; ++x)
            if (memory.word(63 + x, 255 + y) != first[y * 3 + x])
                return false;
    std::uint8_t indexed[256];
    memory.read_indexed8_block(1, 1, 0, 0, indexed);
    if (indexed[morton(0, 0)] != 0x22 || indexed[morton(1, 0)] != 0x11)
        return false;

    // Both palette widths, including a CLUT crossing a row/page boundary.
    const auto *small = memory.palette(255 * 1024 + 64, 16);
    const auto *large = memory.palette(255 * 1024 + 1008, 256);
    const auto *overlapping = memory.palette(256 * 1024 + 64, 16);
    if (small[0] != 0x5678 || large[80] != 0x1122)
        return false;
    const std::uint16_t replacement = 0xabcd;
    if (!memory.upload({64, 256, 1, 1}, &replacement, VramPixelEncoding::native, changed) || !changed)
        return false;
    if (small[0] != 0x5678 || large[80] != replacement || overlapping[0] != replacement)
        return false;
    if (memory.palette(255 * 1024 + 64, 16) != small || memory.palette(255 * 1024 + 1008, 256) != large)
        return false;
    memory.read_indexed8_block(1, 1, 0, 0, indexed);
    if (indexed[morton(0, 0)] != 0xcd || indexed[morton(1, 0)] != 0xab)
        return false;
    const unsigned char packed[]{0, 0x88, 0x77, 0x66, 0x55};
    if (!memory.upload({64, 256, 2, 1}, packed + 1, VramPixelEncoding::little_endian, changed) || !changed ||
        overlapping[0] != 0x7788 || overlapping[1] != 0x5566 || large[80] != 0x7788 || large[81] != 0x5566 ||
        small[0] != 0x5678)
        return false;
    const auto cached_writes = storage.writes;
    if (!memory.upload({64, 256, 16, 1}, overlapping, VramPixelEncoding::native, changed) || changed ||
        storage.writes != cached_writes)
        return false;
    first[1] = 0x4321;
    first[4] = 0x2468;
    if (!memory.upload(rect, first.data(), VramPixelEncoding::native, changed) || !changed || small[0] != first[1] ||
        large[80] != first[4] || overlapping[0] != first[4] || overlapping[1] != first[5])
        return false;
    memory.clear_palette_cache();
    return memory.word(64, 256) == first[4];
}

bool test_failure_is_atomic() {
    Storage storage;
    storage.fail_after = 1;
    NativeTextureMemory memory(storage);
    bool changed;
    const std::uint16_t pixel = 0x1234;
    if (!memory.upload({63, 0, 1, 1}, &pixel, VramPixelEncoding::native, changed))
        return false;
    const std::uint16_t pair[2]{0xffff, 0xffff};
    const auto *cached = memory.palette(63, 16);
    if (memory.upload({63, 0, 2, 1}, pair, VramPixelEncoding::native, changed) || changed)
        return false;
    if (memory.word(63, 0) != pixel || memory.word(64, 0) != 0 || cached[0] != pixel || cached[1] != 0)
        return false;
    return !memory.upload({1023, 511, 2, 1}, pair, VramPixelEncoding::native, changed) &&
           !memory.upload({0, 0, 1, 1}, nullptr, VramPixelEncoding::native, changed) &&
           memory.upload({1024, 512, 0, 0}, nullptr, VramPixelEncoding::native, changed);
}

bool test_gpu_read_hazards() {
    gex::dc::TextureReadSet readers;
    const std::uint16_t u[]{31, 16, 29, 17}, v[]{208, 223, 210, 221};
    readers.include_pal4(1, 1, u, v);
    if (!readers.overlaps({68, 464, 4, 16}) || readers.overlaps({68, 480, 4, 1}) ||
        readers.overlaps({64, 464, 4, 16}) || readers.overlaps({72, 464, 4, 16}))
        return false;
    // Keep earlier submissions in the union until the GPU is fully idle.
    readers.include({127, 255, 2, 2});
    if (!readers.overlaps({68, 464, 1, 1}) || !readers.overlaps({128, 256, 1, 1}) ||
        !readers.overlaps({124, 240, 1, 1}) || readers.overlaps({132, 256, 1, 1}))
        return false;
    readers.clear();
    if (readers.overlaps({0, 0, 1024, 512}))
        return false;
    const std::uint16_t edge[]{256, 256, 256, 256};
    readers.include_pal4(15, 1, edge, edge);
    if (!readers.overlaps({1023, 511, 1, 1}) || readers.overlaps({1023, 495, 1, 1}))
        return false;
    readers.include({0, 0, 1024, 512});
    return readers.overlaps({0, 0, 1, 1}) && readers.overlaps({1023, 511, 1, 1}) && !readers.overlaps({0, 0, 0, 0});
}

bool test_incremental_views() {
    Storage storage;
    NativeTextureMemory memory(storage);
    std::vector<std::uint16_t> reference(256 * 256);
    for (unsigned i = 0; i < reference.size(); ++i)
        reference[i] = static_cast<std::uint16_t>(i * 137 + (i / 256) * 719);
    bool changed;
    if (!memory.upload({0, 0, 256, 256}, reference.data(), VramPixelEncoding::native, changed))
        return false;
    const std::uint16_t u[]{31, 16, 29, 17}, v[]{63, 64, 63, 64};
    const auto needed = gex::dc::sampled_texture_blocks(u, v);
    const std::uint16_t edge[]{256, 256, 256, 256};
    const auto last = gex::dc::sampled_texture_blocks(edge, edge);
    const std::uint16_t full[]{0, 256, 0, 256};
    const auto all = gex::dc::sampled_texture_blocks(full, full);
    for (int mode = 1; mode <= 2; ++mode) {
        std::unique_ptr<std::uint8_t, decltype(&release_aligned)> view(
            static_cast<std::uint8_t *>(allocate_aligned(131072)), &release_aligned);
        if (!view)
            return false;
        std::memset(view.get(), 0xa5, 131072);
        gex::dc::TextureBlockMask dirty;
        dirty.fill(~std::uint64_t{0});
        if (memory.update_view(mode, 0, 0, view.get(), dirty, needed) != 2 ||
            memory.update_view(mode, 0, 0, view.get(), dirty, needed) != 0)
            return false;
        for (unsigned y = 0; y < 256; ++y) {
            for (unsigned x = 0; x < 256; ++x) {
                const bool valid = x >= 16 && x < 32 && y >= 48 && y < 80;
                const unsigned index = morton(x, y);
                if (mode == 1) {
                    const auto expected = valid ? (reference[y * 256 + x / 2] >> ((x & 1) * 8)) & 255 : 0xa5;
                    if (view.get()[index] != expected)
                        return false;
                } else {
                    std::uint16_t actual;
                    std::memcpy(&actual, view.get() + index * 2, sizeof(actual));
                    const auto expected = valid ? gex::dc::ps1_to_argb1555(reference[y * 256 + x]) : 0xa5a5;
                    if (actual != expected)
                        return false;
                }
            }
        }
        if (memory.update_view(mode, 0, 0, view.get(), dirty, last) != 1 ||
            memory.update_view(mode, 0, 0, view.get(), dirty, all) != 253)
            return false;
        for (unsigned y = 0; y < 256; ++y) {
            for (unsigned x = 0; x < 256; ++x) {
                const unsigned index = morton(x, y);
                if (mode == 1) {
                    if (view.get()[index] != ((reference[y * 256 + x / 2] >> ((x & 1) * 8)) & 255))
                        return false;
                } else {
                    std::uint16_t actual;
                    std::memcpy(&actual, view.get() + index * 2, sizeof(actual));
                    if (actual != gex::dc::ps1_to_argb1555(reference[y * 256 + x]))
                        return false;
                }
            }
        }
    }
    return true;
}
} // namespace

int main() {
    const bool layout = test_native_layout_and_lifetime();
    const bool updates = test_partial_uploads_and_palettes();
    const bool failure = test_failure_is_atomic();
    const bool hazards = test_gpu_read_hazards();
    const bool views = test_incremental_views();
    if (!layout || !updates || !failure || !hazards || !views)
        std::fprintf(stderr, "Native Dreamcast textures: layout=%d updates=%d failure=%d hazards=%d views=%d\n", layout,
                     updates, failure, hazards, views);
    return layout && updates && failure && hazards && views ? 0 : 1;
}
