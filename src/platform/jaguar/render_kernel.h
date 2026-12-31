#pragma once

#include <stdint.h>

enum {
    JAG_PAGE_X_SHIFT = 3,
    JAG_PAGE_Y_SHIFT = 4,
    JAG_PAGE_WIDTH = 1 << JAG_PAGE_X_SHIFT,
    JAG_PAGE_HEIGHT = 1 << JAG_PAGE_Y_SHIFT,
    JAG_PAGE_PIXELS = JAG_PAGE_WIDTH * JAG_PAGE_HEIGHT,
    JAG_PAGE_COLUMNS = 1024 / JAG_PAGE_WIDTH,
    JAG_PAGE_COUNT = JAG_PAGE_COLUMNS * (512 / JAG_PAGE_HEIGHT),
    JAG_ROM_TEXTURE = 1,
    JAG_NATIVE_TEXTURE = 2
};

static inline uint16_t jag_reverse_nibbles(uint16_t word) {
    return (uint16_t)((word >> 12) | ((word >> 4) & 0x00f0) | ((word << 4) & 0x0f00) | (word << 12));
}

static inline uint16_t jag_native_word(uint16_t word) {
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    word = (uint16_t)((word << 8) | (word >> 8));
#endif
    return jag_reverse_nibbles(word);
}

static inline uint16_t jag_encode_word(uint16_t word) {
    word = jag_reverse_nibbles(word);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    word = (uint16_t)((word << 8) | (word >> 8));
#endif
    return word;
}

typedef struct JaguarTexturePage {
    uint16_t *words;
    uint16_t stride, flags;
} JaguarTexturePage;

typedef struct JaguarDraw {
    int32_t u, v, du_dx, dv_dx, du_dy, dv_dy;
    int16_t vertex_x[3], vertex_y[3];
    int16_t x, y, width, height;
    uint16_t tpage, clut;
    uint8_t red, green, blue, flags;
    uint8_t blend, opacity;
    uint16_t padding;
} JaguarDraw;

enum { JAG_TEXTURED = 1, JAG_TRIANGLE = 2, JAG_SEMI = 4 };

#ifdef __cplusplus
static_assert(sizeof(JaguarDraw) == 56, "CPU/GPU draw ABI");
#if UINTPTR_MAX == UINT32_MAX
static_assert(sizeof(JaguarTexturePage) == 8, "CPU/GPU texture-page ABI");
#endif
extern "C" {
#else
_Static_assert(sizeof(JaguarDraw) == 56, "CPU/GPU draw ABI");
_Static_assert(sizeof(JaguarTexturePage) == 8, "CPU/GPU texture-page ABI");
#endif
extern JaguarTexturePage gpu_pages[JAG_PAGE_COUNT];
extern JaguarDraw gpu_draws[512];
extern volatile uint32_t gpu_draw_count;
extern uint16_t *gpu_framebuffer;
extern uint32_t gpu_object_list;
extern const uint32_t *gpu_coverage;
#ifdef __cplusplus
}
#endif
