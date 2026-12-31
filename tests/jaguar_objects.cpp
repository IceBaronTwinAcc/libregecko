#include "../src/platform/jaguar/object_processor.h"
#include "../src/platform/jaguar/display_kernel.h"
#include "../src/platform/jaguar/object_kernel.h"
#include "../src/platform/jaguar/stack_guard.h"
#include "../src/platform/jaguar/native_draw_cache.h"

#include <array>
#include <cassert>
#include <cstring>
#include <vector>

namespace {
gex::jaguar::ObjectFrame *restore_during_preparation;
unsigned restore_calls;

void service_display() {
    auto &frame = *restore_during_preparation;
    jag_restore_objects(frame.objects[0], frame.first[0], frame.count);
    ++restore_calls;
}

void word(std::vector<std::uint8_t> &data, std::size_t offset, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        data[offset + i] = static_cast<std::uint8_t>(value >> (24 - i * 8));
}

unsigned scanline(const gex::jaguar::ObjectFrame &frame, unsigned line, std::vector<unsigned> &visible) {
    const auto base = reinterpret_cast<std::uintptr_t>(frame.objects) & 0x3fffff;
    unsigned pc = 0, bitmaps = 0;
    visible.clear();
    for (unsigned steps = 0; steps < 2048; ++steps) {
        assert(pc <= frame.count * 16 && !(pc & 7));
        const auto *phrase = frame.objects[pc / 16] + (pc % 16) / 4;
        const auto high = phrase[0], low = phrase[1], type = low & 7;
        if (type == 4)
            return bitmaps;
        const unsigned y = (low >> 3) & 2047;
        const auto link = (((std::uint64_t(high) << 32) | low) >> 24 & 0x7ffff) * 8;
        if (type == 3) {
            const auto condition = (low >> 14) & 7;
            assert(condition == 1 || condition == 2);
            if (condition == 1 ? line < y : line > y)
                pc = static_cast<unsigned>((link - base) & 0x3fffff);
            else
                pc += 8;
        } else {
            assert(type == 0 && !(pc & 15));
            ++bitmaps;
            if (line >= y && line - y < ((low >> 14) & 1023) * 2)
                visible.push_back(frame.objects[pc / 16][3] & 4095);
            pc = static_cast<unsigned>((link - base) & 0x3fffff);
        }
    }
    assert(false);
    return 0;
}
} // namespace

int main() {
    std::uint32_t core_stack[256]{};
    gex::jaguar::initialize_stack_guard(core_stack);
    assert(gex::jaguar::stack_guard_intact(core_stack));
    core_stack[16] = 0;
    assert(!gex::jaguar::stack_guard_intact(core_stack));
    using namespace gex::jaguar;
    std::vector<std::uint8_t> data(16384 + 512);
    std::memcpy(data.data(), "LGJFS002", 8);
    word(data, 8, 1);
    word(data, 12, static_cast<std::uint32_t>(data.size()));
    std::memcpy(data.data() + 16, "test.idl", 9);
    word(data, 64, 8192);
    word(data, 68, 512);
    word(data, 72, 16384);
    word(data, 76, 512);
    Cartridge cartridge;
    assert(cartridge.mount(data.data(), data.size()));
    std::array<JaguarTexturePage, JAG_PAGE_COUNT> pages{};
    pages[0] = {reinterpret_cast<std::uint16_t *>(data.data() + 8192), 8, JAG_ROM_TEXTURE};
    std::uint16_t palette[16]{};
    for (unsigned i = 1; i < 16; ++i)
        palette[i] = static_cast<std::uint16_t>(i);
    palette[1] = 0x8000;
    pages[4] = {palette, 16, 0};
    pages[5] = {palette + 8, 16, 0};
    JaguarDraw draw{};
    draw.flags = JAG_TEXTURED;
    draw.width = 32;
    draw.height = 16;
    draw.clut = 2;
    draw.opacity = 255;
    draw.red = draw.green = draw.blue = 128;
    draw.du_dx = draw.dv_dy = 65536;
    NativeBitmap bitmap;
    assert(native_bitmap(draw, pages.data(), cartridge, bitmap));
    assert(bitmap.pixels == data.data() + 16384 && bitmap.stride == 2);
    assert(bitmap.colors[1] == 0 && bitmap.colors[2] == 0x1000);
    draw.u = 16 * 65536;
    draw.width = 16;
    assert(native_bitmap(draw, pages.data(), cartridge, bitmap));
    assert(bitmap.pixels == data.data() + 16392);
    draw.u = 1 * 65536;
    assert(!native_bitmap(draw, pages.data(), cartridge, bitmap));
    draw.u = 0;
    draw.flags |= JAG_SEMI;
    assert(!native_bitmap(draw, pages.data(), cartridge, bitmap));
    draw.flags = JAG_TEXTURED;
    palette[2] = 0;
    assert(!native_bitmap(draw, pages.data(), cartridge, bitmap));
    palette[2] = 2;
    palette[0] = 0x8000;
    assert(native_bitmap(draw, pages.data(), cartridge, bitmap));
    assert(!bitmap.transparent);
    palette[0] = 0;
    pages[0].flags = 0;
    assert(!native_bitmap(draw, pages.data(), cartridge, bitmap));
    pages[0].flags = JAG_ROM_TEXTURE;
    draw.height = 17;
    assert(!native_bitmap(draw, pages.data(), cartridge, bitmap));

    ObjectFrame frame;
    assert(append_bitmap(frame, data.data() + 16384, 2, 2, 3, 10, 4, 32, 16, 42, true, false));
    assert(frame.count == 1);
    assert((frame.first[0][1] & 0x3fff) == ((42 + 4 * 2) << 3));
    assert(((frame.first[0][1] >> 14) & 1023) == 16);
    const std::uint64_t second = (std::uint64_t(frame.objects[0][2]) << 32) | frame.objects[0][3];
    assert(((second >> 38) & 127) == 3 * 8);
    assert(((second >> 28) & 1023) == 2);
    assert(((second >> 18) & 1023) == 2);
    assert(((second >> 47) & 1) == 1);
    assert(!append_bitmap(frame, data.data() + 16385, 2, 2, 3, 10, 4, 32, 16, 42, true, false));
    assert(!append_bitmap(frame, data.data() + 16384, 2, 2, 3, 10, 4, 31, 16, 42, true, false));
    assert(frame.count == 1);
    finish_objects(frame);
    assert(frame.objects[1][0] == 0 && frame.objects[1][1] == 4);
    frame.objects[0][0] = frame.objects[0][1] = 0;
    jag_restore_objects(frame.objects[0], frame.first[0], frame.count);
    assert(frame.objects[0][0] == frame.first[0][0] && frame.objects[0][1] == frame.first[0][1]);
    assert(((std::uint64_t(frame.objects[0][2]) << 32) | frame.objects[0][3]) == second);
    {
        ObjectFrame pruned{};
        assert(append_bitmap(pruned, data.data(), 8, 4, 0, 0, 0, 32, 2, 42, true, false));
        assert(append_bitmap(pruned, data.data(), 8, 4, 0, 0, 0, 32, 3, 42, true, false));
        assert(append_bitmap(pruned, data.data(), 2, 2, 0, 16, 0, 32, 2, 42, true, false));
        assert(append_bitmap(pruned, data.data(), 2, 2, 0, -16, 4, 48, 1, 42, true, false));
        assert(append_bitmap(pruned, data.data(), 8, 4, 0, 316, 5, 16, 1, 42, true, false));
        assert(append_bitmap(pruned, data.data(), 80, 4, 0, 0, 6, 320, 1, 42, true, false));
        std::uint32_t coverage[224]{3, 3};
        coverage[4] = 3;
        coverage[5] = 1u << 19;
        coverage[6] = 0xfffff;
        std::uint16_t prefix[7]{};
        const auto first_retained = pruned.first[1][1], second_retained = pruned.objects[2][3];
        restore_during_preparation = &frame;
        frame.objects[0][0] = frame.objects[0][1] = 0;
        restore_calls = 0;
        pruned.count =
            jag_prune_objects(pruned.objects, pruned.first, pruned.count, coverage, prefix, 42, service_display);
        assert(pruned.count == 2 && restore_calls == 6);
        assert(pruned.first[0][1] == first_retained && pruned.objects[1][3] == second_retained);
        const std::uint16_t expected[]{0, 0, 1, 2, 2, 2, 2};
        assert(!std::memcmp(prefix, expected, sizeof(expected)));
        assert(frame.objects[0][0] == frame.first[0][0] && frame.objects[0][1] == frame.first[0][1]);
        pruned.count = jag_finish_objects(pruned.objects, pruned.first, pruned.count, service_display);
        assert(pruned.objects[pruned.count][1] == 4 && restore_calls > 6);
    }
    for (const unsigned depth : {2u, 4u}) {
        ObjectFrame limits{};
        const auto *pixels = reinterpret_cast<const void *>(std::uintptr_t(0xfffff8));
        const unsigned width = 1023 * (depth == 2 ? 16 : 4);
        assert(append_bitmap(limits, pixels, 1023, depth, 15, -2048, 0, width, 1023, 2047, true, false));
        const auto next = reinterpret_cast<std::uintptr_t>(limits.objects[1]);
        const auto expected_first = (std::uint64_t(0xfffff8 >> 3) << 43) |
                                    (std::uint64_t((next >> 3) & 0x7ffff) << 24) | (std::uint64_t(1023) << 14) |
                                    (2047u << 3);
        const auto expected_second = (std::uint64_t(1) << 47) | (std::uint64_t(120) << 38) |
                                     (std::uint64_t(1023) << 28) | (1023u << 18) | (1u << 15) | (depth << 12) | 2048;
        finish_objects(limits);
        assert(((std::uint64_t(limits.objects[0][0]) << 32) | limits.objects[0][1]) == expected_first);
        assert(((std::uint64_t(limits.objects[0][2]) << 32) | limits.objects[0][3]) == expected_second);
    }

    ObjectFrame bands{};
    for (unsigned i = 0; i < 67; ++i)
        assert(append_bitmap(bands, data.data() + 16384, 2, 2, 0, (i % 8) * 16, (i / 8) * 20, 16, 16, 42, true, false));
    finish_objects(bands);
    const auto guarded_count = bands.count;
    finish_objects(bands);
    assert(bands.count == guarded_count);
    for (unsigned i = 0; i < bands.count; ++i)
        bands.objects[i][0] = bands.objects[i][1] = 0;
    jag_restore_objects(bands.objects[0], bands.first[0], bands.count);
    std::vector<unsigned> visible;
    for (unsigned line = 0; line < 420; ++line) {
        assert(scanline(bands, line, visible) <= 8);
        const unsigned y = line >= 42 ? (line - 42) / 2 : 1000;
        const unsigned expected = y < 176 && y % 20 < 16 ? (y / 20 == 8 ? 3 : 8) : 0;
        assert(visible.size() == expected);
        for (unsigned i = 0; i < expected; ++i)
            assert(visible[i] == i * 16);
    }
    bands.count = 0;
    {
        ObjectFrame templates{}, reused{};
        NativeDrawCache cache;
        auto source_draw = draw;
        source_draw.x = 40;
        source_draw.y = 20;
        source_draw.width = 48;
        source_draw.height = 16;
        for (unsigned i = 0; i < 67; ++i)
            assert(append_bitmap(templates, data.data() + 16384, 8, 4, 0, i >= 7 && i < 10 ? 40 + (i - 7) * 16 : 0, 20,
                                 16, 16, 42, true, false));
        cache.remember(0, source_draw, 7, 10, 3);
        std::uint16_t prefix[68];
        for (unsigned i = 0; i < 68; ++i)
            prefix[i] = static_cast<std::uint16_t>(i);
        cache.retain(prefix, 1);
        finish_objects(templates);
        cache.finish(true);
        for (unsigned i = 0; i < templates.count; ++i)
            templates.objects[i][0] = templates.objects[i][1] = 0;
        auto moved = source_draw;
        moved.x += 8;
        moved.y += 5;
        assert(cache.reuse(0, moved, templates, reused) == 3 && reused.count == 3);
        for (unsigned i = 0; i < 3; ++i) {
            assert(((reused.first[i][1] >> 3) & 2047) == 42 + 25 * 2);
            assert(((reused.first[i][1] >> 14) & 1023) == 16);
            assert((reused.objects[i][3] & 4095) == 48 + i * 16);
        }
        for (unsigned change = 0; change < 10; ++change) {
            auto changed = moved;
            switch (change) {
            case 0:
                changed.u += 1;
                break;
            case 1:
                changed.clut += 1;
                break;
            case 2:
                changed.red -= 1;
                break;
            case 3:
                changed.width -= 1;
                break;
            case 4:
                changed.flags |= JAG_SEMI;
                break;
            case 5:
                changed.opacity -= 1;
                break;
            case 6:
                changed.du_dx = -65536;
                break;
            case 7:
                changed.dv_dy = -65536;
                break;
            case 8:
                changed.x = 0;
                break;
            case 9:
                changed.x = 320 - changed.width;
                break;
            }
            assert(!cache.reuse(0, changed, templates, reused));
            assert(reused.count == 3);
        }
        reused.count = 1023;
        assert(!cache.reuse(0, moved, templates, reused) && reused.count == 1023);
        reused.count = 0;
        cache.invalidate({12, 0, 1, 1});
        assert(cache.reuse(0, moved, templates, reused) == 3);
        reused.count = 0;
        cache.invalidate({32, 0, 1, 1});
        assert(!cache.reuse(0, moved, templates, reused));
        cache.remember(0, source_draw, 7, 10, 3);
        cache.finish(true);
        cache.invalidate({0, 0, 1, 1});
        assert(!cache.reuse(0, moved, templates, reused));
        cache.clear();
        assert(!cache.reuse(0, moved, templates, reused));
        cache.remember(0, source_draw, 7, 10, 3);
        for (unsigned i = 9; i < 68; ++i)
            --prefix[i];
        cache.retain(prefix, 1);
        assert(!cache.reuse(0, moved, templates, reused));
        cache.remember(0, source_draw, 7, 10, 3);
        cache.retain(prefix, 0);
        assert(!cache.reuse(0, moved, templates, reused));
    }
    for (unsigned i = 0; i < 1024; ++i)
        assert(append_bitmap(bands, data.data() + 16384, 2, 2, 0, 0, 0, 16, 16, 42, true, false));
    finish_objects(bands);
    assert(scanline(bands, 0, visible) == 1024 && visible.empty());
}
