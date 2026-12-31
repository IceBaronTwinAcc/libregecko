#include "cartridge.h"
#include "render_kernel.h"
#include "texture_memory.h"
#include "object_processor.h"
#include "native_atlas.h"
#include "native_draw_cache.h"
#include "stack_guard.h"
#include "raster_coverage.h"
#include "gex/platform/renderer.h"
#include "gex/platform/timer.h"

#include <jaguar.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
extern char __gpu_image_start[], __gpu_image_end[], __gpu_image_dest[], __gpu_entry[];
volatile std::uint32_t jaguar_native_draws;
std::uint32_t jaguar_native_rejections[9];
std::uint32_t jaguar_prepare_ms, jaguar_gpu_ms, jaguar_present_ms, jaguar_upload_ms;
std::uint32_t jaguar_atlas_hits, jaguar_atlas_misses;
std::uint32_t jaguar_native_ms, jaguar_patch_ms;
std::uint32_t jaguar_cached_draws;
std::uint32_t jaguar_raster_batches;
}

namespace {
alignas(8) std::uint16_t frames[2][320 * 224];
unsigned back_buffer;
gex::jaguar::ObjectFrame object_frames[2];
gex::jaguar::RasterCoverage raster_coverage;
#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
void start_raster(const std::uint32_t *coverage) {
    gpu_coverage = coverage;
    jag_core_start(JAG_GPU_BASE, __gpu_image_start, __gpu_image_end, __gpu_image_dest, __gpu_entry);
    ++jaguar_raster_batches;
}
#endif
std::uint32_t native_pages[JAG_PAGE_COUNT / 32];
gex::jaguar::NativeAtlas atlas(gex::jaguar::resolve_texture_on_dsp);
const std::uint8_t *resolve_texture(const JaguarTexturePage &page) {
    return atlas.resolve_page(page);
}
gex::jaguar::TextureMemory textures(gpu_pages, gex::jaguar::upload_texture_on_dsp, resolve_texture);
gex::jaguar::NativeDrawCache native_cache;

[[noreturn]] void render_error(const char *text) {
    std::fprintf(stderr, "Jaguar renderer: %s\n", text);
    std::abort();
}

bool append_native(gex::jaguar::ObjectFrame &frame, const JaguarDraw &draw, unsigned &banks, bool &cacheable) {
    gex::jaguar::NativeBitmap bitmap;
    unsigned rejection = 0;
    const bool converted = atlas.sample(draw, gpu_pages, bitmap);
    if (!converted && !gex::jaguar::native_bitmap(draw, gpu_pages, gex::jaguar::cartridge(), bitmap, &rejection)) {
        ++jaguar_native_rejections[rejection];
        return false;
    }
    if (converted) {
        const int x = draw.x - bitmap.left_pad;
        const unsigned width = draw.width + bitmap.left_pad + bitmap.right_pad;
        const auto count = frame.count;
        if (count + (bitmap.black_mask ? 2 : 1) > 1024)
            return false;
        if (bitmap.black_mask && !gex::jaguar::append_bitmap(frame, bitmap.black_mask, 2, 2, 15, x, draw.y, width,
                                                             draw.height, jaguar_display_top, true, false))
            return false;
        if (!gex::jaguar::append_bitmap(frame, bitmap.pixels, bitmap.stride, bitmap.depth, bitmap.bank, x, draw.y,
                                        width, draw.height, jaguar_display_top, bitmap.transparent, false)) {
            frame.count = count;
            return false;
        }
        return true;
    }
    unsigned bank = 0;
    while (bank < banks && std::memcmp(frame.palettes + bank * 16, bitmap.colors, sizeof(bitmap.colors)))
        ++bank;
    if (bank >= (atlas.enabled() ? 15u : 16u)) {
        ++jaguar_native_rejections[8];
        return false;
    }
    if (bank == banks) {
        std::memcpy(frame.palettes + bank * 16, bitmap.colors, sizeof(bitmap.colors));
        ++banks;
    }
    if (!gex::jaguar::append_bitmap(frame, bitmap.pixels, bitmap.stride, 2, bank, draw.x, draw.y, draw.width,
                                    draw.height, jaguar_display_top, bitmap.transparent, false))
        return false;
    const unsigned x = (draw.tpage & 15) * 64 + ((std::uint32_t(draw.u) >> 16) & 255) / 4;
    const unsigned y = (draw.tpage & 16) * 16 + ((std::uint32_t(draw.v) >> 16) & 255);
    for (unsigned py = y / 16; py <= (y + draw.height - 1) / 16; ++py)
        for (unsigned px = x / 8; px <= (x + draw.width / 4 - 1) / 8; ++px) {
            const unsigned index = py * JAG_PAGE_COLUMNS + px;
            if (gpu_pages[index].flags & JAG_NATIVE_TEXTURE)
                native_pages[index / 32] |= 1u << (index % 32);
        }
    cacheable = false;
    return true;
}

void cover_row(unsigned y, std::uint32_t mask) {
    raster_coverage.cover(y, mask);
}

void mark_patch(const JaguarDraw &draw) {
    const unsigned left = unsigned(draw.x) & ~3u;
    const unsigned right = (unsigned(draw.x + draw.width) + 3) & ~3u;
    const unsigned first = left >> 4, last = (right - 1) >> 4;
    const auto mask = ((1u << (last - first + 1)) - 1) << first;
    for (int y = draw.y; y < draw.y + draw.height; ++y)
        cover_row(y, mask);
}

void append_patches(gex::jaguar::ObjectFrame &frame) {
    // Patches contain the final scene, so they can be coalesced and displayed after all native objects.
    std::uint16_t prefix[1025];
    gex::jaguar::prune_objects_on_dsp(frame, raster_coverage.actual, prefix);
    native_cache.retain(prefix, gpu_draw_count);
    for (unsigned top = 0; top < 224;) {
        unsigned bottom = top + 1;
        while (bottom < 224 && raster_coverage.actual[bottom] == raster_coverage.actual[top])
            ++bottom;
        for (unsigned column = 0; column < 20;) {
            if (!(raster_coverage.actual[top] & (1u << column))) {
                ++column;
                continue;
            }
            const auto first = column++;
            while (column < 20 && (raster_coverage.actual[top] & (1u << column)))
                ++column;
            if (!gex::jaguar::append_bitmap(frame, frames[back_buffer] + top * 320 + first * 16, 80, 4, 0, first * 16,
                                            top, (column - first) * 16, bottom - top, jaguar_display_top, false,
                                            false)) {
                frame.count = 0;
                native_cache.clear();
                for (unsigned y = 0; y < 224; ++y)
                    cover_row(y, 0xfffffu);
                if (!gex::jaguar::append_bitmap(frame, frames[back_buffer], 80, 4, 0, 0, 0, 320, 224,
                                                jaguar_display_top, false, false))
                    render_error("object list exhausted");
                return;
            }
        }
        top = bottom;
    }
}

JaguarDraw *reserve(int x, int y, int width, int height) {
    const int left = std::max(x, 0), top = std::max(y, 0);
    const int right = std::min(x + width, 320), bottom = std::min(y + height, 224);
    if (left >= right || top >= bottom)
        return nullptr;
    if (gpu_draw_count == 512)
        render_error("draw queue exhausted");
    auto *draw = &gpu_draws[gpu_draw_count++];
    *draw = {};
    draw->x = static_cast<std::int16_t>(left);
    draw->y = static_cast<std::int16_t>(top);
    draw->width = static_cast<std::int16_t>(right - left);
    draw->height = static_cast<std::int16_t>(bottom - top);
    draw->opacity = 255;
    return draw;
}

void material(JaguarDraw &draw, const gex::TexturedQuadDraw &source) {
    draw.tpage = source.tpage;
    draw.clut = source.clut;
    draw.red = source.red;
    draw.green = source.green;
    draw.blue = source.blue;
    draw.blend = source.blend_mode;
    draw.opacity = source.opacity;
    draw.flags |= JAG_TEXTURED | (source.semi_transparent ? JAG_SEMI : 0);
}

void triangle(const gex::TexturedQuadDraw &source, int a, int b, int c) {
    auto determinant = [&](int p, int q) -> std::int64_t {
        return std::int64_t(source.x[p] - source.x[a]) * (source.y[q] - source.y[a]) -
               std::int64_t(source.x[q] - source.x[a]) * (source.y[p] - source.y[a]);
    };
    auto det = determinant(b, c);
    if (!det)
        return;
    if (det < 0) {
        std::swap(b, c);
        det = -det;
    }
    const auto left = std::min({source.x[a], source.x[b], source.x[c]});
    const auto top = std::min({source.y[a], source.y[b], source.y[c]});
    const auto right = std::max({source.x[a], source.x[b], source.x[c]});
    const auto bottom = std::max({source.y[a], source.y[b], source.y[c]});
    auto *draw = reserve(left, top, right - left, bottom - top);
    if (!draw)
        return;
    material(*draw, source);
    draw->flags |= JAG_TRIANGLE;
    const int points[]{a, b, c};
    for (int i = 0; i < 3; ++i) {
        draw->vertex_x[i] = source.x[points[i]];
        draw->vertex_y[i] = source.y[points[i]];
    }
    auto gradients = [&](const std::uint16_t *coordinates, std::int32_t &start, std::int32_t &dx, std::int32_t &dy) {
        const auto d1 = int(coordinates[b]) - coordinates[a], d2 = int(coordinates[c]) - coordinates[a];
        dx = static_cast<std::int32_t>(
            (std::int64_t(d1) * (source.y[c] - source.y[a]) - std::int64_t(d2) * (source.y[b] - source.y[a])) * 65536 /
            det);
        dy = static_cast<std::int32_t>(
            (std::int64_t(d2) * (source.x[b] - source.x[a]) - std::int64_t(d1) * (source.x[c] - source.x[a])) * 65536 /
            det);
        start = static_cast<std::int32_t>(std::uint32_t(coordinates[a]) * 65536u) + dx * (draw->x - source.x[a]) +
                dy * (draw->y - source.y[a]) + (dx + dy) / 2;
    };
    gradients(source.u, draw->u, draw->du_dx, draw->du_dy);
    gradients(source.v, draw->v, draw->dv_dx, draw->dv_dy);
}

class Renderer final : public gex::RendererBackend {
  public:
    bool uses_direct_submission() const override {
        return true;
    }
    bool upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding) override {
        const auto start = gex_milliseconds();
        if (!textures.upload(rect, pixels, encoding, gex::jaguar::rom_reads())) {
            std::fprintf(stderr, "Jaguar textures: RAM=%lu ROM=%lu\n", static_cast<unsigned long>(textures.ram_bytes()),
                         static_cast<unsigned long>(textures.rom_bytes()));
            render_error("texture upload failed");
        }
        atlas.invalidate(rect);
        native_cache.invalidate(rect);
        jaguar_upload_ms += gex_milliseconds() - start;
        return true;
    }
    void reset_vram() override {
        auto &frame = object_frames[back_buffer];
        frame.count = 0;
        gex::jaguar::finish_objects(frame);
        gex::jaguar::present_objects(frame, frames[back_buffer]);
        back_buffer ^= 1;
        textures.reset();
        atlas.invalidate({0, 0, 1024, 512});
        native_cache.clear();
    }
    void submit_packet_chain(int) override {}
    void begin_frame() override {
        gpu_draw_count = 0;
        jaguar_upload_ms = 0;
    }
    void draw_solid_rect(const gex::SolidRectDraw &source) override {
        if (auto *draw = reserve(source.x, source.y, source.width, source.height)) {
            draw->red = source.red;
            draw->green = source.green;
            draw->blue = source.blue;
            draw->blend = source.blend_mode;
            draw->opacity = source.opacity;
            draw->flags = source.semi_transparent ? JAG_SEMI : 0;
        }
    }
    void draw_sprite(const gex::SpriteDraw &source) override {
        if (!source.textured) {
            draw_solid_rect({source.x, source.y, source.width, source.height, source.red, source.green, source.blue,
                             source.blend_mode, source.semi_transparent});
            return;
        }
        if (auto *draw = reserve(source.x, source.y, source.width, source.height)) {
            draw->tpage = source.tpage;
            draw->clut = source.clut;
            draw->red = source.red;
            draw->green = source.green;
            draw->blue = source.blue;
            draw->blend = source.blend_mode;
            draw->flags = JAG_TEXTURED | (source.semi_transparent ? JAG_SEMI : 0);
            draw->u = (int(source.u) + draw->x - source.x) * 65536;
            draw->v = (int(source.v) + draw->y - source.y) * 65536;
            draw->du_dx = draw->dv_dy = 65536;
        }
    }
    void draw_textured_quad(const gex::TexturedQuadDraw &source) override {
        if (source.x[0] == source.x[2] && source.x[1] == source.x[3] && source.y[0] == source.y[1] &&
            source.y[2] == source.y[3]) {
            const int width = source.x[1] - source.x[0], height = source.y[2] - source.y[0];
            if (!width || !height)
                return;
            auto *draw = reserve(std::min(source.x[0], source.x[1]), std::min(source.y[0], source.y[2]),
                                 std::abs(width), std::abs(height));
            if (!draw)
                return;
            material(*draw, source);
            draw->du_dx = (int(source.u[1]) - source.u[0]) * 65536 / width;
            draw->dv_dy = (int(source.v[2]) - source.v[0]) * 65536 / height;
            draw->u = int(source.u[0]) * 65536 + draw->du_dx * (draw->x - source.x[0]) + draw->du_dx / 2;
            draw->v = int(source.v[0]) * 65536 + draw->dv_dy * (draw->y - source.y[0]) + draw->dv_dy / 2;
        } else {
            triangle(source, 0, 1, 2);
            triangle(source, 1, 3, 2);
        }
    }
    int present() override {
        const auto start = gex_milliseconds();
        jaguar_raster_batches = 0;
        gex::jaguar::clear_framebuffer(frames[back_buffer]);
        const auto hits = atlas.cache_hits(), misses = atlas.cache_misses();
        auto &frame = object_frames[back_buffer];
        frame.count = 0;
        // Previous coverage is only a scheduling hint; native pruning uses this frame's actual coverage.
        raster_coverage.begin();
        gpu_framebuffer = frames[back_buffer];
#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
        if (raster_coverage.has_active())
            start_raster(raster_coverage.active);
#endif
        std::fill_n(native_pages, JAG_PAGE_COUNT / 32, 0);
        std::fill_n(jaguar_native_rejections, 9, 0);
        if (atlas.enabled())
            std::memcpy(frame.palettes, atlas.palette(), sizeof(frame.palettes));
        unsigned banks = atlas.enabled() ? 15 : 0, native_draws = 0, solids = 0;
        jaguar_cached_draws = 0;
        for (unsigned i = 0; i < gpu_draw_count; ++i) {
            const auto &draw = gpu_draws[i];
            const auto first = frame.count, previous_draws = native_draws;
            bool cacheable = true;
            if (const auto cached = native_cache.reuse(i, draw, object_frames[back_buffer ^ 1], frame)) {
                native_draws += cached;
                ++jaguar_cached_draws;
                native_cache.remember(i, draw, first, frame.count, cached);
                continue;
            }
            bool native = append_native(frame, draw, banks, cacheable);
            if (!native && !draw.flags && draw.opacity == 255 && draw.width % 4 == 0 && solids < 64) {
                const auto color =
                    static_cast<std::uint16_t>(((draw.red >> 3) << 11) | ((draw.blue >> 3) << 6) | (draw.green >> 2));
                std::fill_n(frame.solids[solids], 4, color);
                native = gex::jaguar::append_bitmap(frame, frame.solids[solids], 0, 4, 0, draw.x, draw.y, draw.width,
                                                    draw.height, jaguar_display_top, false, true);
                if (native)
                    ++solids;
                cacheable = false;
            }
            if (native) {
                ++native_draws;
                if (cacheable)
                    native_cache.remember(i, draw, first, frame.count, native_draws - previous_draws);
                else
                    native_cache.discard(i);
                continue;
            }
            const unsigned pieces = (draw.width / 16 + 2) * (draw.height / 16 + 2);
            if (draw.flags == JAG_TEXTURED && draw.opacity == 255 && !((draw.tpage >> 7) & 3) &&
                (draw.du_dx == 65536 || draw.du_dx == -65536) && (draw.dv_dy == 65536 || draw.dv_dy == -65536) &&
                !draw.dv_dx && !draw.du_dy &&
                (draw.width >= 16 || (atlas.enabled() && (draw.x == 0 || draw.x + draw.width == 320))) &&
                frame.count + pieces + gpu_draw_count - i <= 1024) {
                auto piece = draw;
                for (int y = 0; y < draw.height;) {
                    const unsigned v =
                        ((std::uint32_t(draw.v + y * draw.dv_dy) >> 16) ^ (draw.dv_dy < 0 ? 15u : 0u)) & 255;
                    const auto height = std::min<int>(16 - (v & 15), draw.height - y);
                    piece.y = draw.y + y;
                    piece.height = height;
                    piece.v = draw.v + y * draw.dv_dy;
                    for (int x = 0; x < draw.width;) {
                        const unsigned u =
                            ((std::uint32_t(draw.u + x * draw.du_dx) >> 16) ^ (draw.du_dx < 0 ? 31u : 0u)) & 255;
                        const unsigned alignment = atlas.enabled() ? 4 : 16;
                        const unsigned boundary =
                            (u % alignment) && draw.x + x != 0 ? alignment - (u % alignment) : 32 - (u & 31);
                        const auto width = std::min<int>(boundary, draw.width - x);
                        piece.x = draw.x + x;
                        piece.width = width;
                        piece.u = draw.u + x * draw.du_dx;
                        if (append_native(frame, piece, banks, cacheable))
                            ++native_draws;
                        else {
                            mark_patch(piece);
                            cacheable = false;
                        }
                        x += width;
                    }
                    y += height;
                }
            } else {
                mark_patch(draw);
                cacheable = false;
            }
            if (cacheable)
                native_cache.remember(i, draw, first, frame.count, native_draws - previous_draws);
            else
                native_cache.discard(i);
        }
        const auto native_ready = gex_milliseconds();
        jaguar_native_ms = native_ready - start;
        append_patches(frame);
        const auto bitmaps = frame.count;
        gex::jaguar::finish_objects_on_dsp(frame);
        native_cache.finish(bitmaps != frame.count);
        jaguar_native_draws = native_draws;
#ifdef GEX_JAGUAR_VALIDATE_OBJECTS
        gpu_coverage = nullptr;
#endif
        const auto prepared = gex_milliseconds();
        jaguar_prepare_ms = prepared - start;
        jaguar_patch_ms = prepared - native_ready;
        jaguar_atlas_hits = atlas.cache_hits() - hits;
        jaguar_atlas_misses = atlas.cache_misses() - misses;
#ifdef GEX_JAGUAR_VALIDATE_OBJECTS
        jag_core_start(JAG_GPU_BASE, __gpu_image_start, __gpu_image_end, __gpu_image_dest, __gpu_entry);
        ++jaguar_raster_batches;
#endif
        // Let the GPU own the shared bus instead of polling it continuously from ROM.
        while (jag_core_running(JAG_GPU_BASE))
            asm volatile("stop #0x2000" ::: "memory");
#ifndef GEX_JAGUAR_VALIDATE_OBJECTS
        if (raster_coverage.pending_pixels)
            start_raster(raster_coverage.pending);
        while (jag_core_running(JAG_GPU_BASE))
            asm volatile("stop #0x2000" ::: "memory");
#endif
        if (!gex::jaguar::stack_guard_intact(__jaguar_gpu_stack_guard) ||
            !gex::jaguar::stack_guard_intact(__jaguar_dsp_stack_guard))
            render_error("coprocessor stack overflow");
        const auto rendered = gex_milliseconds();
        jaguar_gpu_ms = rendered - prepared;
        gex::jaguar::present_objects(frame, frames[back_buffer]);
        jaguar_present_ms = gex_milliseconds() - rendered;
        textures.finish_frame(native_pages);
        back_buffer ^= 1;
        return 1;
    }
};
Renderer renderer;
} // namespace

void gex::jaguar::initialize_renderer() {
    initialize_stack_guard(__jaguar_gpu_stack_guard);
    if (!atlas.mount(cartridge().find("JAG/TEXTURES.OP")))
        render_error("native texture atlas invalid");
    gex::bind_renderer(&renderer);
}
