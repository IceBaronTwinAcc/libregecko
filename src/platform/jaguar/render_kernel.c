#include <stdint.h>
#include "render_kernel.h"

/* The GPU CRT clears BSS on every dispatch; CPU-owned inputs must survive it. */
#define SHARED __attribute__((section(".data.shared"), aligned(4)))
JaguarTexturePage pages[JAG_PAGE_COUNT] SHARED;
JaguarDraw draws[512] SHARED;
volatile uint32_t draw_count SHARED;
uint16_t *framebuffer SHARED;
uint32_t object_list SHARED;
const uint32_t *coverage SHARED;

/* GPU-local RAM supports word accesses, not a halfword palette. */
#ifdef __JRISC__
#define LOCAL __attribute__((section(".lbss"), aligned(4)))
#else
#define LOCAL
#endif
/* RGB16 plus separate nonzero-source and PS1 semi-transparency flags. */
static uint32_t palette[16] LOCAL;

static uint16_t vram(unsigned x, unsigned y) {
    const JaguarTexturePage *page =
        pages + ((y & 511) >> JAG_PAGE_Y_SHIFT) * JAG_PAGE_COLUMNS + ((x & 1023) >> JAG_PAGE_X_SHIFT);
    if (!page->words)
        return 0;
    const uint16_t word = page->words[(y & (JAG_PAGE_HEIGHT - 1)) * page->stride + (x & (JAG_PAGE_WIDTH - 1))];
    if (page->flags & JAG_NATIVE_TEXTURE)
        return jag_native_word(word);
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    return page->flags & JAG_ROM_TEXTURE ? (uint16_t)((word << 8) | (word >> 8)) : word;
#else
    return word;
#endif
}

static unsigned component(unsigned value, unsigned gain) {
    value = value * gain >> 7;
    return value > 31 ? 31 : value;
}

static uint16_t color(unsigned pixel, const JaguarDraw *draw) {
    unsigned r = pixel & 31, g = (pixel >> 5) & 31, b = (pixel >> 10) & 31;
    if (draw->red != 128 || draw->green != 128 || draw->blue != 128) {
        r = component(r, draw->red);
        g = component(g, draw->green);
        b = component(b, draw->blue);
    }
    return (uint16_t)((r << 11) | (b << 6) | (g << 1) | (g >> 4));
}

static uint16_t blend(uint16_t source, uint16_t destination, unsigned mode, unsigned opacity) {
    unsigned result = 0;
    for (unsigned i = 0; i < 3; ++i) {
        const unsigned shift = i == 0 ? 11 : i == 1 ? 6 : 1;
        const int a = (source >> shift) & 31, b = (destination >> shift) & 31;
        int c = mode == 0 ? (a + b) >> 1 : mode == 1 ? a + b : mode == 2 ? b - a : b + (a >> 2);
        if (c < 0)
            c = 0;
        if (c > 31)
            c = 31;
        if (opacity < 255) {
            /* The bounded numerator permits exact division by 255 using shifts. */
            const unsigned weighted = c * opacity + b * (255 - opacity) + 127;
            c = (weighted + 1 + (weighted >> 8)) >> 8;
        }
        result |= (unsigned)c << shift;
    }
    return (uint16_t)(result | ((result >> 5) & 1));
}

static void sprite4(const JaguarDraw *draw) {
    const unsigned base_x = (draw->tpage & 15) * 64, base_y = (draw->tpage & 16) * 16;
    const unsigned start_u = (uint32_t)draw->u >> 16, start_v = (uint32_t)draw->v >> 16;
    const unsigned reverse = draw->du_dx < 0, step_v = draw->dv_dy < 0 ? 255 : 1;
    const unsigned width = draw->width, height = draw->height;
    const uint32_t bounds = (2u << ((draw->x + width - 1) >> 4)) - (1u << (draw->x >> 4));
    uint16_t *row = framebuffer + draw->y * 320 + draw->x;
    for (unsigned y = 0, v = start_v; y < height; ++y, v += step_v) {
        uint16_t *destination = row;
        const uint32_t mask = (coverage ? coverage[draw->y + y] : 0xffffffffu) & bounds;
        if (!mask) {
            row += 320;
            continue;
        }
        unsigned u = start_u & 255, remaining = width;
        const unsigned texture_y = base_y + (v & 255);
        const uint16_t *source = 0;
        unsigned page_x = ~0u, page_flags = 0;
        while (remaining) {
            const unsigned screen_x = draw->x + width - remaining;
            if (!(mask & (1u << (screen_x >> 4)))) {
                unsigned skip = 16 - (screen_x & 15);
                if (skip > remaining)
                    skip = remaining;
                remaining -= skip;
                destination += skip;
                u = (reverse ? u - skip : u + skip) & 255;
                continue;
            }
            const unsigned texture_x = base_x + (u >> 2);
            if (page_x != texture_x >> JAG_PAGE_X_SHIFT) {
                page_x = texture_x >> JAG_PAGE_X_SHIFT;
                const JaguarTexturePage *page = pages + (texture_y >> JAG_PAGE_Y_SHIFT) * JAG_PAGE_COLUMNS + page_x;
                source = page->words ? page->words + (texture_y & (JAG_PAGE_HEIGHT - 1)) * page->stride : 0;
                page_flags = page->flags;
            }
            unsigned word = source ? source[texture_x & (JAG_PAGE_WIDTH - 1)] : 0;
            if (page_flags & JAG_NATIVE_TEXTURE) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
                word = (uint16_t)((word << 8) | (word >> 8));
#endif
            } else {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
                if (page_flags & JAG_ROM_TEXTURE)
                    word = (uint16_t)((word << 8) | (word >> 8));
#endif
            }
            if (((page_flags & JAG_NATIVE_TEXTURE) != 0) != reverse)
                word = jag_reverse_nibbles((uint16_t)word);
            const unsigned first = (u ^ (reverse ? 3 : 0)) & 3;
            word >>= first * 4;
            unsigned count = 4 - first;
            if (count > remaining)
                count = remaining;
            if (count > 16 - (screen_x & 15))
                count = 16 - (screen_x & 15);
            remaining -= count;
            u = (reverse ? u - count : u + count) & 255;
            while (count) {
                const uint32_t entry = palette[word & 15];
                if (count >= 2 && !((uintptr_t)destination & 3)) {
                    const uint32_t next = palette[(word >> 4) & 15];
                    if ((entry & next) & 0x10000) {
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
                        const uint32_t pair = (entry << 16) | (uint16_t)next;
#else
                        const uint32_t pair = (next << 16) | (uint16_t)entry;
#endif
                        __builtin_memcpy(__builtin_assume_aligned(destination, 4), &pair, 4);
                    } else {
                        if (entry >> 16)
                            destination[0] = (uint16_t)entry;
                        if (next >> 16)
                            destination[1] = (uint16_t)next;
                    }
                    destination += 2;
                    word >>= 8;
                    count -= 2;
                } else {
                    if (entry >> 16)
                        *destination = (uint16_t)entry;
                    ++destination;
                    word >>= 4;
                    --count;
                }
            }
        }
        row += 320;
    }
}

int main(void) {
#ifdef __JRISC__
    /* A 68000 longword write can expose a torn OLP to the Object Processor. */
    *(volatile uint32_t *)0xf00020 = object_list;
#else
    for (unsigned y = 0; y < 224; ++y)
        for (unsigned block = 0; block < 20; ++block)
            if (!coverage || (coverage[y] & (1u << block)))
                for (unsigned x = 0; x < 16; x += 2) {
                    const uint32_t zero = 0;
                    __builtin_memcpy(__builtin_assume_aligned(framebuffer + y * 320 + block * 16 + x, 4), &zero, 4);
                }
#endif
    /* Texture pages remain immutable until this dispatch finishes. */
    uint32_t palette_clut = ~0u, palette_tint = 0;
    for (unsigned index = 0; index < draw_count; ++index) {
        const JaguarDraw command = draws[index];
        const JaguarDraw *draw = &command;
        if (coverage) {
            const unsigned left = (unsigned)draw->x >> 4;
            const unsigned right = (unsigned)(draw->x + draw->width - 1) >> 4;
            const uint32_t mask = ((1u << (right - left + 1)) - 1) << left;
            unsigned y = 0;
            while (y < (unsigned)draw->height && !(coverage[draw->y + y] & mask))
                ++y;
            if (y == (unsigned)draw->height)
                continue;
        }
        const unsigned depth = (draw->tpage >> 7) & 3;
        const unsigned base_x = (draw->tpage & 15) * 64, base_y = (draw->tpage & 16) * 16;
        uint32_t tint;
        __builtin_memcpy(&tint, &draw->red, sizeof(tint));
        if ((draw->flags & JAG_TEXTURED) && depth == 0 && (palette_clut != draw->clut || palette_tint != tint)) {
            for (unsigned c = 0; c < 16; ++c) {
                const unsigned pixel = vram((draw->clut & 63) * 16 + c, draw->clut >> 6);
                palette[c] = ((pixel & 0x8000) << 16) | (pixel ? 0x10000u : 0) | color(pixel, draw);
            }
            palette_clut = draw->clut;
            palette_tint = tint;
        }
        if (depth == 0 && draw->flags == JAG_TEXTURED && draw->opacity == 255 &&
            (draw->du_dx == 65536 || draw->du_dx == -65536) && !draw->dv_dx && !draw->du_dy &&
            (draw->dv_dy == 65536 || draw->dv_dy == -65536)) {
            sprite4(draw);
            continue;
        }
        int32_t edge[3], edge_dx[3], edge_dy[3];
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned next = i == 2 ? 0 : i + 1;
            const int dx = draw->vertex_x[next] - draw->vertex_x[i];
            const int dy = draw->vertex_y[next] - draw->vertex_y[i];
            edge[i] = (int32_t)((uint32_t)dx * (uint32_t)(2 * draw->y + 1 - 2 * draw->vertex_y[i]) -
                                (uint32_t)dy * (uint32_t)(2 * draw->x + 1 - 2 * draw->vertex_x[i]));
            if (!(dy < 0 || (dy == 0 && dx > 0)))
                edge[i] = (int32_t)((uint32_t)edge[i] - 1);
            edge_dx[i] = -dy * 2;
            edge_dy[i] = dx * 2;
        }
        int32_t row_u = draw->u, row_v = draw->v;
        int32_t row_e0 = edge[0], row_e1 = edge[1], row_e2 = edge[2];
        for (int y = 0; y < draw->height; ++y) {
            uint16_t *destination = framebuffer + (draw->y + y) * 320 + draw->x;
            const uint32_t mask = coverage ? coverage[draw->y + y] : 0xffffffffu;
            int32_t u = row_u, v = row_v, e0 = row_e0, e1 = row_e1, e2 = row_e2;
            for (int x = 0; x < draw->width; ++x) {
                if (!(mask & (1u << ((draw->x + x) >> 4)))) {
                    unsigned skip = 16 - ((draw->x + x) & 15);
                    if (skip > (unsigned)(draw->width - x))
                        skip = draw->width - x;
                    u += draw->du_dx * skip;
                    v += draw->dv_dx * skip;
                    e0 += edge_dx[0] * skip;
                    e1 += edge_dx[1] * skip;
                    e2 += edge_dx[2] * skip;
                    x += skip - 1;
                    continue;
                }
                if (!(draw->flags & JAG_TRIANGLE) || ((e0 | e1 | e2) >= 0)) {
                    unsigned pixel = 0x7fff;
                    uint16_t shaded;
                    if (draw->flags & JAG_TEXTURED) {
                        const unsigned tx = ((uint32_t)u >> 16) & 255, ty = ((uint32_t)v >> 16) & 255;
                        if (depth == 0) {
                            const unsigned word = vram(base_x + (tx >> 2), base_y + ty);
                            const uint32_t entry = palette[(word >> ((tx & 3) * 4)) & 15];
                            pixel = entry >> 16;
                            shaded = (uint16_t)entry;
                        } else if (depth == 1) {
                            const unsigned word = vram(base_x + (tx >> 1), base_y + ty);
                            const unsigned entry = (word >> ((tx & 1) * 8)) & 255;
                            pixel = vram((draw->clut & 63) * 16 + entry, draw->clut >> 6);
                            shaded = color(pixel, draw);
                        } else {
                            pixel = vram(base_x + tx, base_y + ty);
                            shaded = color(pixel, draw);
                        }
                    } else {
                        shaded = (uint16_t)(((draw->red >> 3) << 11) | ((draw->blue >> 3) << 6) | (draw->green >> 2));
                    }
                    if (pixel || !(draw->flags & JAG_TEXTURED)) {
                        if (((draw->flags & JAG_SEMI) && (!(draw->flags & JAG_TEXTURED) || (pixel & 0x8000))) ||
                            draw->opacity != 255)
                            shaded = blend(shaded, destination[x], draw->blend, draw->opacity);
                        destination[x] = shaded;
                    }
                }
                u += draw->du_dx;
                v += draw->dv_dx;
                e0 += edge_dx[0];
                e1 += edge_dx[1];
                e2 += edge_dx[2];
            }
            row_u += draw->du_dy;
            row_v += draw->dv_dy;
            row_e0 += edge_dy[0];
            row_e1 += edge_dy[1];
            row_e2 += edge_dy[2];
        }
    }
    return 0;
}
