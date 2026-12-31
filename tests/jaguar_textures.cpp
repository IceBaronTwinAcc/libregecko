#include "../src/platform/jaguar/texture_memory.h"
#include "../src/platform/jaguar/raster_coverage.h"
#include "../src/platform/jaguar/texture_kernel.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cstring>

int jaguar_raster();

namespace {
std::array<std::uint16_t, 320 * 224> framebuffer;
unsigned transfer_rows;

void service_transfer() {
    ++transfer_rows;
}

void upload(std::uint16_t *destination, const void *source, unsigned width, unsigned height,
            unsigned destination_stride, unsigned source_stride, VramPixelEncoding encoding) {
    const JaguarTextureTransfer transfer{
        destination,   static_cast<const std::uint8_t *>(source),   width, height, destination_stride,
        source_stride, encoding == VramPixelEncoding::little_endian};
    jag_upload_texture(&transfer, service_transfer);
}

void draw(unsigned width, unsigned depth, unsigned clut = 0) {
    gpu_framebuffer = framebuffer.data();
    gpu_draw_count = 1;
    auto &command = gpu_draws[0];
    command = {};
    command.width = static_cast<std::int16_t>(width);
    command.height = 1;
    command.tpage = static_cast<std::uint16_t>(depth << 7);
    command.clut = static_cast<std::uint16_t>(clut);
    command.red = command.green = command.blue = 128;
    command.flags = JAG_TEXTURED;
    command.opacity = 255;
    command.du_dx = command.dv_dy = 65536;
    jaguar_raster();
}
} // namespace

void run(gex::jaguar::TextureMemory::Transfer transfer) {
    using namespace gex::jaguar;
    RomReadCache reads;
    std::array<std::uint32_t, 224> coverage{};
    gpu_framebuffer = framebuffer.data();
    framebuffer.fill(0x5aa5);
    gpu_draw_count = 1;
    gpu_draws[0] = {};
    gpu_draws[0].x = 3;
    gpu_draws[0].width = 30;
    gpu_draws[0].height = 2;
    gpu_draws[0].red = 255;
    gpu_draws[0].opacity = 255;
    coverage[0] = 1u << 1;
    coverage[1] = 1u;
    gpu_coverage = coverage.data();
    jaguar_raster();
    for (unsigned x = 0; x < 64; ++x)
        assert(framebuffer[x] == (x >= 16 && x < 32 ? 0xf800 : 0x5aa5));
    for (unsigned x = 0; x < 32; ++x)
        assert(framebuffer[320 + x] == (x < 3 ? 0 : x < 16 ? 0xf800 : 0x5aa5));
    gpu_coverage = nullptr;
    TextureMemory memory(gpu_pages, transfer);
    alignas(4) std::array<std::uint8_t, 16 * 32 * 2> rom{};
    for (std::size_t i = 0; i < rom.size(); i += 2)
        rom[i] = 31;
    auto loaded = rom;
    reads.remember(loaded.data(), rom.data(), 512);
    reads.remember(loaded.data() + 512, rom.data() + 512, 512);
    assert(reads.find(loaded.data() + 128, 768) == rom.data() + 128);
    assert(!reads.find(loaded.data() + 1000, 25));
    assert(memory.upload({0, 0, 16, 32}, loaded.data(), VramPixelEncoding::little_endian, reads));
    assert(memory.rom_bytes() == rom.size() && memory.ram_bytes() == 0);
    loaded.fill(0);
    draw(4, 2);
    assert(framebuffer[0] == 0xf800 && framebuffer[3] == 0xf800);

    const std::uint16_t blue = 0x7c00;
    assert(memory.upload({1, 0, 1, 1}, &blue, VramPixelEncoding::native, reads));
    assert(memory.ram_bytes() == 256 && memory.rom_bytes() == rom.size() - 256);
    draw(4, 2);
    assert(framebuffer[0] == 0xf800 && framebuffer[1] == 0x07c0 && framebuffer[2] == 0xf800);
    assert(rom[2] == 31 && rom[3] == 0);
    std::array<std::uint32_t, JAG_PAGE_COUNT / 32> pinned{};
    pinned[0] = 1;
    memory.finish_frame(pinned.data());
    const auto *displayed = gpu_pages[0].words;
    const std::uint16_t red = 31;
    assert(memory.upload({1, 0, 1, 1}, &red, VramPixelEncoding::native, reads));
    assert(gpu_pages[0].words != displayed);
    assert(jag_native_word(displayed[1]) == blue);
    assert(jag_native_word(gpu_pages[0].words[1]) == red);
    pinned[0] = 0;
    memory.finish_frame(pinned.data());

    // A reused or modified read buffer cannot masquerade as the original cartridge bytes.
    loaded[0] = 1;
    assert(!reads.find(loaded.data(), loaded.size()));
    assert(memory.upload({0, 0, 16, 32}, loaded.data(), VramPixelEncoding::little_endian, reads));
    assert(memory.rom_bytes() == 0 && memory.ram_bytes() == rom.size());
    memory.reset();

    std::array<std::uint16_t, 256> palette{};
    palette[1] = 0x001f;
    palette[2] = 0x03e0;
    palette[3] = 0x7c00;
    assert(memory.upload({512, 480, 256, 1}, palette.data(), VramPixelEncoding::native, reads));
    std::array<std::uint16_t, 8 * 16> texture{};
    texture[0] = 0x3210;
    assert(memory.upload({0, 0, 8, 16}, texture.data(), VramPixelEncoding::native, reads));
    draw(4, 0, (480 << 6) | (512 >> 4));
    assert(framebuffer[0] == 0 && framebuffer[1] == 0xf800 && framebuffer[2] == 0x003f && framebuffer[3] == 0x07c0);
    texture[0] = 0x0102;
    assert(memory.upload({0, 0, 8, 16}, texture.data(), VramPixelEncoding::native, reads));
    draw(2, 1, (480 << 6) | (512 >> 4));
    assert(framebuffer[0] == 0x003f && framebuffer[1] == 0xf800);

    palette[4] = 0x8000;
    assert(memory.upload({512, 480, 256, 1}, palette.data(), VramPixelEncoding::native, reads));
    texture.fill(0x4321);
    assert(memory.upload({0, 0, 8, 16}, texture.data(), VramPixelEncoding::native, reads));
    draw(36, 0, (480 << 6) | (512 >> 4));
    auto sprite = gpu_draws[0];
    sprite.height = 2;
    sprite.u = 65536;
    sprite.red = 64;
    gpu_draws[0] = {};
    gpu_draws[0].width = 36;
    gpu_draws[0].height = 2;
    gpu_draws[0].blue = gpu_draws[0].opacity = 255;
    gpu_draws[1] = sprite;
    gpu_draw_count = 2;
    jaguar_raster();
    assert(framebuffer[0] == 0x003f && framebuffer[1] == 0x07c0 && framebuffer[2] == 0 && framebuffer[3] == 0x7800);
    assert(framebuffer[30] == 0 && framebuffer[31] == 0x07c0 && framebuffer[35] == 0x07c0);
    assert(framebuffer[320] == framebuffer[0] && framebuffer[320 + 35] == 0x07c0);
    gpu_draws[1].u = 254 * 65536;
    gpu_draws[1].width = 8;
    jaguar_raster();
    assert(framebuffer[0] == 0x07c0 && framebuffer[1] == 0x07c0 && framebuffer[2] == 0x7800 && framebuffer[5] == 0);

    palette[17] = 0x7c00;
    assert(memory.upload({512, 480, 256, 1}, palette.data(), VramPixelEncoding::native, reads));
    draw(4, 0, (480 << 6) | (512 >> 4));
    for (unsigned i = 1; i < 4; ++i) {
        gpu_draws[i] = gpu_draws[0];
        gpu_draws[i].x = i * 4;
        if (i >= 2)
            gpu_draws[i].red = 64;
        if (i == 3)
            ++gpu_draws[i].clut;
    }
    gpu_draw_count = 4;
    jaguar_raster();
    assert(framebuffer[0] == 0xf800 && framebuffer[4] == 0xf800);
    assert(framebuffer[8] == 0x7800 && framebuffer[12] == 0x07c0);

    palette[2] = 0x83e0;
    texture[0] = 0x0102;
    assert(memory.upload({512, 480, 256, 1}, palette.data(), VramPixelEncoding::native, reads));
    assert(memory.upload({0, 0, 8, 16}, texture.data(), VramPixelEncoding::native, reads));
    draw(2, 1, (480 << 6) | (512 >> 4));
    auto translucent = gpu_draws[0];
    translucent.flags |= JAG_SEMI;
    gpu_draws[0] = {};
    gpu_draws[0].width = 2;
    gpu_draws[0].height = 1;
    gpu_draws[0].blue = gpu_draws[0].opacity = 255;
    gpu_draws[1] = translucent;
    gpu_draw_count = 2;
    jaguar_raster();
    assert(framebuffer[0] == 0x03de && framebuffer[1] == 0xf800);

    std::array<std::uint16_t, 64 * 32> flipped{};
    for (unsigned y = 0; y < 32; ++y)
        for (unsigned x = 0; x < 64; ++x)
            for (unsigned n = 0; n < 4; ++n)
                flipped[y * 64 + x] |= ((y * 3 + x * 4 + n) % 5) << (n * 4);
    alignas(8) std::array<std::uint8_t, sizeof(flipped)> flipped_rom{};
    for (unsigned i = 0; i < flipped.size(); ++i) {
        flipped_rom[i * 2] = static_cast<std::uint8_t>(flipped[i]);
        flipped_rom[i * 2 + 1] = static_cast<std::uint8_t>(flipped[i] >> 8);
    }
    const auto flipped_copy = flipped_rom;
    for (const bool rom_source : {false, true}) {
        if (rom_source) {
            reads.remember(flipped_copy.data(), flipped_rom.data(), flipped_copy.size());
            assert(memory.upload({0, 0, 64, 32}, flipped_copy.data(), VramPixelEncoding::little_endian, reads));
        } else {
            assert(memory.upload({0, 0, 64, 32}, flipped.data(), VramPixelEncoding::native, reads));
        }
        for (const int dx : {-1, 1})
            for (const int dy : {-1, 1})
                for (const unsigned u : {0u, 31u, 254u}) {
                    gpu_draw_count = 1;
                    auto &sprite = gpu_draws[0];
                    sprite = {};
                    sprite.x = 3;
                    sprite.y = 2;
                    sprite.width = 69;
                    sprite.height = 19;
                    sprite.u = u * 65536 + 32768;
                    sprite.v = (dy < 0 ? 3 : 15) * 65536 + 32768;
                    sprite.du_dx = dx * 65536;
                    sprite.dv_dy = dy * 65536;
                    sprite.clut = (480 << 6) | (512 >> 4);
                    sprite.red = 64;
                    sprite.green = sprite.blue = 128;
                    sprite.opacity = 255;
                    sprite.flags = JAG_TEXTURED;
                    coverage.fill(0);
                    for (unsigned y = 2; y < 21; ++y)
                        coverage[y] = y % 3 == 0 ? 0 : y % 3 == 1 ? 1u << 19 : y & 1 ? 0x15 : 0x0a;
                    gpu_coverage = coverage.data();
                    framebuffer.fill(0x5aa5);
                    jaguar_raster();
                    const auto packed = framebuffer;
                    sprite.vertex_x[0] = sprite.vertex_y[0] = 0;
                    sprite.vertex_x[1] = sprite.vertex_y[2] = 1024;
                    sprite.vertex_y[1] = sprite.vertex_x[2] = 0;
                    sprite.flags |= JAG_TRIANGLE;
                    framebuffer.fill(0x5aa5);
                    jaguar_raster();
                    assert(framebuffer == packed);
                }
    }
    gpu_coverage = nullptr;
    gpu_draw_count = 2;
    gpu_draws[0] = {};
    gpu_draws[0].x = 8;
    gpu_draws[0].y = 9;
    gpu_draws[0].width = gpu_draws[0].height = 4;
    gpu_draws[0].red = 64;
    gpu_draws[0].opacity = 255;
    gpu_draws[0].flags = JAG_TRIANGLE | JAG_SEMI;
    gpu_draws[0].blend = 1;
    gpu_draws[0].vertex_x[0] = gpu_draws[0].vertex_x[2] = 8;
    gpu_draws[0].vertex_x[1] = 12;
    gpu_draws[0].vertex_y[0] = gpu_draws[0].vertex_y[1] = 9;
    gpu_draws[0].vertex_y[2] = 13;
    gpu_draws[1] = gpu_draws[0];
    gpu_draws[1].vertex_x[0] = gpu_draws[1].vertex_x[1] = 12;
    gpu_draws[1].vertex_y[1] = 13;
    jaguar_raster();
    for (unsigned y = 0; y < 224; ++y)
        for (unsigned x = 0; x < 320; ++x)
            assert(framebuffer[y * 320 + x] == (x >= 8 && x < 12 && y >= 9 && y < 13 ? 8u << 11 : 0));
    for (unsigned mode = 0; mode < 4; ++mode) {
        gpu_draws[0] = {};
        gpu_draws[0].width = 256;
        gpu_draws[0].height = 1;
        gpu_draws[0].red = 248;
        gpu_draws[0].green = 16;
        gpu_draws[0].blue = 72;
        gpu_draws[0].opacity = 255;
        gpu_draw_count = 257;
        for (unsigned alpha = 0; alpha < 256; ++alpha) {
            auto &layer = gpu_draws[alpha + 1];
            layer = {};
            layer.x = static_cast<std::int16_t>(alpha);
            layer.width = layer.height = 1;
            layer.red = 56;
            layer.green = 136;
            layer.blue = 248;
            layer.flags = JAG_SEMI;
            layer.blend = static_cast<std::uint8_t>(mode);
            layer.opacity = static_cast<std::uint8_t>(alpha);
        }
        jaguar_raster();
        for (unsigned alpha = 0; alpha < 256; ++alpha) {
            unsigned expected = 0;
            const int source[]{7, 31, 17}, destination[]{31, 9, 2};
            const unsigned shift[]{11, 6, 1};
            for (unsigned channel = 0; channel < 3; ++channel) {
                const int a = source[channel], b = destination[channel];
                int mixed = mode == 0 ? (a + b) / 2 : mode == 1 ? a + b : mode == 2 ? b - a : b + a / 4;
                mixed = std::min(std::max(mixed, 0), 31);
                mixed = (mixed * alpha + b * (255 - alpha) + 127) / 255;
                expected |= unsigned(mixed) << shift[channel];
            }
            expected |= (expected >> 5) & 1;
            assert(framebuffer[alpha] == expected);
        }
        const auto whole = framebuffer;
        framebuffer.fill(0);
        gpu_coverage = coverage.data();
        for (unsigned batch = 0; batch < 3; ++batch) {
            coverage.fill(0);
            for (unsigned block = batch; block < 20; block += 3)
                coverage[0] |= 1u << block;
            jaguar_raster();
        }
        assert(framebuffer == whole);
        RasterCoverage batches;
        for (const auto mask : {0x55555u, 0xaaaaau, 0xfffffu, 0u, 0x80001u}) {
            batches.begin();
            framebuffer.fill(0);
            gpu_coverage = batches.active;
            if (batches.has_active())
                jaguar_raster();
            batches.cover(0, mask & 0x0f0f0u);
            batches.cover(0, mask);
            batches.cover(0, mask);
            assert(batches.actual[0] == mask);
            assert(!(batches.active[0] & batches.pending[0]));
            gpu_coverage = batches.pending;
            if (batches.pending_pixels)
                jaguar_raster();
            for (unsigned x = 0; x < 320; ++x)
                if (batches.actual[0] & (1u << (x >> 4)))
                    assert(framebuffer[x] == whole[x]);
        }
        gpu_coverage = nullptr;
    }
    assert(!memory.upload({1023, 0, 2, 1}, texture.data(), VramPixelEncoding::native, reads));
    memory.reset();
    assert(memory.ram_bytes() == 0 && memory.rom_bytes() == 0);
}

int main() {
    for (const auto encoding : {VramPixelEncoding::native, VramPixelEncoding::little_endian}) {
        std::array<std::uint8_t, 1 + 13 * 3 * 2> source{};
        std::array<std::uint16_t, 7 * 3> destination;
        destination.fill(0x5aa5);
        for (unsigned y = 0; y < 3; ++y)
            for (unsigned x = 0; x < 5; ++x) {
                const auto word = static_cast<std::uint16_t>(0x1234 + x * 271 + y * 353);
                auto *bytes = source.data() + 1 + (y * 13 + x) * 2;
                if (encoding == VramPixelEncoding::native)
                    std::memcpy(bytes, &word, 2);
                else {
                    bytes[0] = static_cast<std::uint8_t>(word);
                    bytes[1] = static_cast<std::uint8_t>(word >> 8);
                }
            }
        const auto before = transfer_rows;
        upload(destination.data() + 1, source.data() + 1, 5, 3, 7, 13, encoding);
        assert(transfer_rows - before == 3);
        for (unsigned y = 0; y < 3; ++y)
            for (unsigned x = 0; x < 7; ++x) {
                const auto word = static_cast<std::uint16_t>(0x1234 + (x - 1) * 271 + y * 353);
                assert(destination[y * 7 + x] == (x >= 1 && x < 6 ? jag_encode_word(word) : 0x5aa5));
            }
    }
    run(nullptr);
    run(upload);
    assert(transfer_rows != 0);
}
