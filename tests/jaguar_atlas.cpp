#include "../src/platform/jaguar/native_atlas.h"
#include "../src/platform/jaguar/texture_memory.h"
#include "../src/platform/jaguar/raw_page_kernel.h"
#include "../src/platform/jaguar/texture_kernel.h"

#include <array>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
const gex::jaguar::NativeAtlas *resolver;
unsigned serviced;
void service() {
    ++serviced;
}
void transfer(std::uint16_t *destination, const void *source, unsigned width, unsigned height,
              unsigned destination_stride, unsigned source_stride, VramPixelEncoding encoding) {
    const JaguarTextureTransfer job{
        destination,   static_cast<const std::uint8_t *>(source),   width, height, destination_stride,
        source_stride, encoding == VramPixelEncoding::little_endian};
    jag_upload_texture(&job, service);
}
const std::uint8_t *resolve_index(const JaguarTexturePage &page, const std::uint8_t *image, unsigned count,
                                  unsigned index) {
    return jag_resolve_page(&page, image, count, index, service);
}
const std::uint8_t *resolve(const JaguarTexturePage &page) {
    return resolver->resolve_page(page);
}
unsigned word(const std::vector<std::uint8_t> &data, unsigned offset) {
    return (unsigned(data[offset]) << 24) | (unsigned(data[offset + 1]) << 16) | (unsigned(data[offset + 2]) << 8) |
           data[offset + 3];
}
void word(std::vector<std::uint8_t> &data, unsigned offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        data[offset + i] = static_cast<std::uint8_t>(value >> (24 - i * 8));
}
unsigned color(const std::uint8_t *p) {
    return (unsigned(p[0]) << 8) | p[1];
}
unsigned pixel_index(const gex::jaguar::NativeBitmap &bitmap, unsigned x, unsigned y) {
    return (bitmap.pixels[y * 16 + x / 2] >> ((x & 1) ? 0 : 4)) & 15;
}
unsigned bitmap_color(const gex::jaguar::NativeBitmap &bitmap, const gex::jaguar::NativeAtlas &atlas, unsigned x,
                      unsigned y = 0) {
    if (bitmap.depth == 2 && bitmap.transparent && !pixel_index(bitmap, x, y))
        return 0;
    return bitmap.depth == 4 ? color(bitmap.pixels + y * 64 + x * 2)
                             : color(atlas.palette() + (bitmap.bank * 16 + pixel_index(bitmap, x, y)) * 2);
}
bool bitmap_opaque(const gex::jaguar::NativeBitmap &bitmap, unsigned x, unsigned y = 0) {
    if (!bitmap.transparent)
        return true;
    if (bitmap.depth == 2)
        return pixel_index(bitmap, x, y) != 0;
    return color(bitmap.pixels + y * 64 + x * 2) ||
           (bitmap.black_mask && (bitmap.black_mask[y * 16 + x / 2] & (0xf0 >> ((x & 1) * 4))));
}
} // namespace

int main(int argc, char **argv) {
    assert(argc == 2);
    std::ifstream input(argv[1], std::ios::binary);
    const std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
    using namespace gex::jaguar;
    NativeAtlas atlas;
    assert(atlas.mount({data.data(), static_cast<std::uint32_t>(data.size())}));
    std::array<JaguarTexturePage, JAG_PAGE_COUNT> pages{};
    alignas(8) std::uint16_t pixels[128];
    for (auto &pixel : pixels)
        pixel = jag_encode_word(0x1111);
    pixels[0] = jag_encode_word(0x3210);
    pixels[2] = jag_encode_word(0x1112);
    std::uint16_t palette[16]{0, 31, 0x8000, 0x3e0};
    pages[0] = {pixels, 8, JAG_NATIVE_TEXTURE};
    pages[4] = {palette, 16, 0};
    pages[5] = {palette + 8, 16, 0};
    JaguarDraw draw{};
    draw.flags = JAG_TEXTURED;
    draw.width = 32;
    draw.height = 16;
    draw.clut = 2;
    draw.red = draw.green = draw.blue = 128;
    draw.opacity = 255;
    draw.du_dx = draw.dv_dy = 65536;
    NativeBitmap bitmap;
    assert(atlas.sample(draw, pages.data(), bitmap));
    {
        const auto *raw = atlas.resolve_page(pages[0]);
        assert(raw);
        NativeAtlas dsp(resolve_index);
        assert(dsp.mount({data.data(), static_cast<std::uint32_t>(data.size())}));
        serviced = 0;
        assert(dsp.resolve_page(pages[0]) == raw && serviced >= 32);
        std::array<std::uint8_t, 16 * 11 * 2 + 1> source{};
        for (const auto flags : std::array<unsigned, 3>{0, JAG_ROM_TEXTURE, JAG_NATIVE_TEXTURE}) {
            for (unsigned i = 0; i < 128; ++i) {
                const auto value = jag_native_word(pixels[i]);
                auto *destination = source.data() + 1 + ((i / 8) * 11 + i % 8) * 2;
                if (flags == JAG_ROM_TEXTURE) {
                    destination[0] = static_cast<std::uint8_t>(value);
                    destination[1] = static_cast<std::uint8_t>(value >> 8);
                } else {
                    const auto encoded = flags == JAG_NATIVE_TEXTURE ? jag_encode_word(value) : value;
                    std::memcpy(destination, &encoded, 2);
                }
            }
            const JaguarTexturePage input{reinterpret_cast<std::uint16_t *>(source.data() + 1), 11,
                                          static_cast<std::uint16_t>(flags)};
            assert(atlas.resolve_page(input) == raw);
            assert(dsp.resolve_page(input) == raw);
            source[1] ^= 1;
            assert(!atlas.resolve_page(input));
            assert(!dsp.resolve_page(input));
        }
        std::array<std::uint16_t, 128> extra;
        extra.fill(0x2222);
        assert(atlas.resolve_page({extra.data(), 8, 0}));
        assert(!atlas.resolve_page({extra.data(), 7, 0}));
        assert(!atlas.resolve_page({nullptr, 8, 0}));

        for (const auto upload : std::array<TextureMemory::Transfer, 2>{nullptr, transfer}) {
            std::array<JaguarTexturePage, JAG_PAGE_COUNT> resident{};
            resolver = &atlas;
            TextureMemory memory(resident.data(), upload, resolve);
            RomReadCache reads;
            std::array<std::uint16_t, 128> unpacked{};
            for (unsigned i = 0; i < 128; ++i)
                unpacked[i] = jag_native_word(pixels[i]);
            auto collision = unpacked;
            // The first two words produce the same fingerprint state as 0x3210, 0x1111.
            collision[0] = 0x2f50;
            collision[1] = 0x4911;
            assert(!atlas.resolve_page({collision.data(), 8, 0}));
            assert(!dsp.resolve_page({collision.data(), 8, 0}));
            assert(memory.upload({0, 0, 8, 16}, unpacked.data(), VramPixelEncoding::native, reads));
            assert(memory.ram_bytes() == 0 && memory.rom_bytes() == 256);
            assert(reinterpret_cast<const std::uint8_t *>(resident[0].words) == raw);
            auto changed = std::uint16_t(unpacked[1] ^ 1);
            assert(memory.upload({1, 0, 1, 1}, &changed, VramPixelEncoding::native, reads));
            assert(memory.ram_bytes() == 256 && memory.rom_bytes() == 0);
            assert(memory.upload({1, 0, 1, 1}, &unpacked[1], VramPixelEncoding::native, reads));
            assert(memory.ram_bytes() == 0 && memory.rom_bytes() == 256);
            assert(memory.upload({1, 0, 1, 1}, &changed, VramPixelEncoding::native, reads));
            std::array<std::uint32_t, JAG_PAGE_COUNT / 32> pinned{};
            pinned[0] = 1;
            memory.finish_frame(pinned.data());
            const auto *displayed = resident[0].words;
            assert(memory.upload({1, 0, 1, 1}, &unpacked[1], VramPixelEncoding::native, reads));
            assert(memory.ram_bytes() == 0 && memory.rom_bytes() == 256);
            assert(jag_native_word(displayed[1]) == changed);
            assert(memory.upload({1, 0, 1, 1}, &changed, VramPixelEncoding::native, reads));
            memory.finish_frame(pinned.data());
            displayed = resident[0].words;
            assert(memory.upload({0, 0, 8, 16}, unpacked.data(), VramPixelEncoding::native, reads));
            assert(memory.ram_bytes() == 0 && memory.rom_bytes() == 256);
            assert(jag_native_word(displayed[1]) == changed);
            memory.reset();
        }
    }
    assert((bitmap.depth == 4 || bitmap.depth == 2) && bitmap.transparent);
    assert(bitmap.stride == (bitmap.depth == 4 ? 8 : 2));
    assert(bitmap_color(bitmap, atlas, 0) == 0 && bitmap_color(bitmap, atlas, 1) == 0xf800);
    assert(bitmap_color(bitmap, atlas, 2) == 0 && bitmap_color(bitmap, atlas, 3) == 0x3f);
    assert(!bitmap_opaque(bitmap, 0) && bitmap_opaque(bitmap, 2));
    if (bitmap.depth == 4)
        assert(bitmap.black_mask && bitmap.black_mask[1] == 0x10);
    {
        const auto original = draw;
        for (unsigned flip = 0; flip < 4; ++flip) {
            draw.u = flip & 1 ? 31 * 65536 : 0;
            draw.v = flip & 2 ? 15 * 65536 : 0;
            draw.du_dx = flip & 1 ? -65536 : 65536;
            draw.dv_dy = flip & 2 ? -65536 : 65536;
            assert(atlas.sample(draw, pages.data(), bitmap));
            for (unsigned y = 0; y < 16; ++y)
                for (unsigned x = 0; x < 32; ++x) {
                    const unsigned sx = flip & 1 ? 31 - x : x, sy = flip & 2 ? 15 - y : y;
                    const auto packed = jag_native_word(pixels[sy * 8 + sx / 4]);
                    const auto source = palette[(packed >> ((sx & 3) * 4)) & 15];
                    const unsigned r = source & 31, g = (source >> 5) & 31, b = (source >> 10) & 31;
                    const unsigned expected = (r << 11) | (b << 6) | (g << 1) | (g >> 4);
                    assert(bitmap_color(bitmap, atlas, x, y) == expected);
                    assert(bitmap_opaque(bitmap, x, y) == bool(source));
                }
            draw.width = 31;
            draw.u += draw.du_dx;
            assert(atlas.sample(draw, pages.data(), bitmap));
            assert(bitmap.left_pad == 1 && bitmap.right_pad == 0);
            draw.u -= draw.du_dx;
            draw.x = 319;
            draw.width = 1;
            assert(atlas.sample(draw, pages.data(), bitmap));
            assert(bitmap.left_pad == 0 && bitmap.right_pad == 15);
            draw.x = 0;
            draw.width = 32;
        }
        draw = original;
    }
    {
        const auto original = draw;
        // These pages share the primary bucket but have distinct alternate buckets.
        constexpr unsigned aliases[]{50, 121, 159, 168, 274, 333};
        auto select = [&](unsigned page) {
            const unsigned x = page % JAG_PAGE_COLUMNS, y = page / JAG_PAGE_COLUMNS;
            draw.tpage = static_cast<std::uint16_t>((x / 8) | (y >= 16 ? 16 : 0));
            draw.u = (x % 8) * 32 * 65536;
            draw.v = (y % 16) * 16 * 65536;
        };
        for (const auto page : aliases) {
            pages[page] = pages[0];
            select(page);
            assert(atlas.sample(draw, pages.data(), bitmap));
        }
        const auto hits = atlas.cache_hits(), misses = atlas.cache_misses();
        for (const auto page : aliases) {
            select(page);
            assert(atlas.sample(draw, pages.data(), bitmap));
        }
        assert(atlas.cache_hits() == hits + 6 && atlas.cache_misses() == misses);
        atlas.invalidate({(333 % JAG_PAGE_COLUMNS) * 8, (333 / JAG_PAGE_COLUMNS) * 16, 1, 1});
        for (const auto page : aliases) {
            select(page);
            assert(atlas.sample(draw, pages.data(), bitmap));
            pages[page] = {};
        }
        assert(atlas.cache_hits() == hits + 11 && atlas.cache_misses() == misses + 1);
        draw = original;
        atlas.invalidate({0, 0, 1024, 512});
    }
    {
        assert(atlas.sample(draw, pages.data(), bitmap));
        const auto hits = atlas.cache_hits(), misses = atlas.cache_misses();
        atlas.invalidate({16, 8, 1, 1});
        atlas.invalidate({33, 1, 1, 1});
        assert(atlas.sample(draw, pages.data(), bitmap));
        assert(atlas.cache_hits() == hits + 1 && atlas.cache_misses() == misses);
        atlas.invalidate({16, 8, 1, 1});
        atlas.invalidate({7, 15, 1, 1});
        assert(atlas.sample(draw, pages.data(), bitmap));
        assert(atlas.cache_misses() == misses + 1);
        atlas.invalidate({16, 8, 1, 1});
        atlas.invalidate({47, 0, 1, 1});
        assert(atlas.sample(draw, pages.data(), bitmap));
        assert(atlas.cache_misses() == misses + 2);
    }
    {
        const auto original = draw;
        const Rect16 updates[]{{248, 0, 16, 1},  {504, 0, 16, 1}, {1016, 15, 8, 2},  {0, 0, 512, 1},
                               {512, 0, 512, 1}, {33, 1, 1, 1},   {1023, 511, 1, 1}, {0, 0, 0, 16}};
        for (const unsigned page : {31u, 32u, 63u, 64u, 127u, 128u, 4095u}) {
            pages[page] = pages[0];
            const int x = (page % JAG_PAGE_COLUMNS) * 8, y = (page / JAG_PAGE_COLUMNS) * 16;
            draw.tpage = static_cast<std::uint16_t>((x / 64) | (y >= 256 ? 16 : 0));
            draw.u = (x % 64) * 4 * 65536;
            draw.v = (y % 256) * 65536;
            assert(atlas.sample(draw, pages.data(), bitmap));
            for (const auto rect : updates) {
                const auto misses = atlas.cache_misses();
                const bool pixels = x < rect.x + rect.w && x + 8 > rect.x && y < rect.y + rect.h && y + 16 > rect.y;
                const bool palette = 32 < rect.x + rect.w && 48 > rect.x && 0 < rect.y + rect.h && 1 > rect.y;
                atlas.invalidate(rect);
                assert(atlas.sample(draw, pages.data(), bitmap));
                assert(atlas.cache_misses() == misses + unsigned(rect.w && rect.h && (pixels || palette)));
            }
            pages[page] = {};
        }
        draw = original;
        atlas.invalidate({0, 0, 1024, 512});
    }
    draw.u = 65536;
    draw.width = 31;
    assert(atlas.sample(draw, pages.data(), bitmap));
    assert(bitmap.left_pad == 1 && bitmap.right_pad == 0);
    draw.x = 16;
    assert(!atlas.sample(draw, pages.data(), bitmap));
    draw.x = 319;
    draw.u = 0;
    draw.width = 1;
    assert(atlas.sample(draw, pages.data(), bitmap));
    assert(bitmap.left_pad == 0 && bitmap.right_pad == 15);
    draw.u = 8 * 65536;
    assert(!atlas.sample(draw, pages.data(), bitmap));
    draw.u = 0;
    draw.x = 16;
    draw.width = 4;
    assert(!atlas.sample(draw, pages.data(), bitmap));
    draw.u = 4 * 65536;
    assert(atlas.sample(draw, pages.data(), bitmap) && !bitmap.black_mask);
    assert(bitmap_color(bitmap, atlas, 0) == 0xf800);
    draw.u = 0;
    draw.v = 65536;
    draw.height = 15;
    assert(atlas.sample(draw, pages.data(), bitmap) && !bitmap.black_mask);
    draw.v = 0;
    draw.height = 16;
    draw.width = 32;
    draw.x = 0;
    pixels[0] = jag_encode_word(0x1111);
    atlas.invalidate({0, 0, 1, 1});
    assert(!atlas.sample(draw, pages.data(), bitmap));
    pixels[0] = jag_encode_word(0x3210);
    atlas.invalidate({0, 0, 1, 1});
    assert(atlas.sample(draw, pages.data(), bitmap));
    palette[0] = 0x8000;
    atlas.invalidate({32, 0, 1, 1});
    assert(atlas.sample(draw, pages.data(), bitmap));
    assert(!bitmap.transparent && !bitmap.black_mask);
    draw.red = 64;
    assert(!atlas.sample(draw, pages.data(), bitmap));
    draw.red = 128;
    draw.flags |= JAG_SEMI;
    assert(!atlas.sample(draw, pages.data(), bitmap));

    alignas(8) std::uint8_t rom[288]{};
    for (unsigned i = 0; i < 128; ++i) {
        rom[i * 2] = 0x11;
        rom[i * 2 + 1] = 0x11;
    }
    rom[0] = 0x10;
    rom[1] = 0x32;
    rom[4] = 0x12;
    rom[5] = 0x11;
    palette[0] = 0;
    for (unsigned i = 0; i < 16; ++i) {
        rom[256 + i * 2] = static_cast<std::uint8_t>(palette[i]);
        rom[257 + i * 2] = static_cast<std::uint8_t>(palette[i] >> 8);
    }
    pages[0] = {reinterpret_cast<std::uint16_t *>(rom), 8, JAG_ROM_TEXTURE};
    pages[4] = {reinterpret_cast<std::uint16_t *>(rom + 256), 16, JAG_ROM_TEXTURE};
    pages[5] = {reinterpret_cast<std::uint16_t *>(rom + 272), 16, JAG_ROM_TEXTURE};
    draw.flags = JAG_TEXTURED;
    atlas.invalidate({0, 0, 1024, 512});
    assert(atlas.sample(draw, pages.data(), bitmap));
    assert(bitmap.transparent && bitmap_color(bitmap, atlas, 1) == 0xf800);
    pages[0] = {};
    atlas.invalidate({0, 0, 1, 1});
    assert(!atlas.sample(draw, pages.data(), bitmap));

    for (const auto offset :
         {0u, 8u, 16u, 20u, 24u, 32u + 8, 32u + 16, 32u + 24, 32u + 28, word(data, 20), word(data, 20) + 4}) {
        auto corrupt = data;
        word(corrupt, offset, 0xffffffffu);
        assert(!atlas.mount({corrupt.data(), static_cast<std::uint32_t>(corrupt.size())}));
        assert(!atlas.enabled());
    }
    {
        auto corrupt = data;
        const auto index = word(data, 20);
        word(corrupt, index + 4, word(data, index + 4) + 2);
        assert(!atlas.mount({corrupt.data(), static_cast<std::uint32_t>(corrupt.size())}));
        corrupt = data;
        std::swap_ranges(corrupt.begin() + index, corrupt.begin() + index + 8, corrupt.begin() + index + 8);
        assert(!atlas.mount({corrupt.data(), static_cast<std::uint32_t>(corrupt.size())}));
        corrupt = data;
        corrupt[word(data, index + 4)] ^= 1;
        assert(!atlas.mount({corrupt.data(), static_cast<std::uint32_t>(corrupt.size())}));
    }
    {
        auto truncated = data;
        truncated.resize(truncated.size() - 8);
        word(truncated, 12, static_cast<std::uint32_t>(truncated.size()));
        assert(!atlas.mount({truncated.data(), static_cast<std::uint32_t>(truncated.size())}));
    }
    assert(atlas.mount({nullptr, 0}) && !atlas.enabled());
}
