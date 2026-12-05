#pragma once

#include <cstddef>
#include <cstdint>

struct DrawEnvironment {
    std::uint16_t x0;
    std::uint16_t y0;
    std::uint16_t width;
    std::uint16_t height;
    std::uint16_t x1;
    std::uint16_t y1;
    std::uint32_t reserved0[2];
    std::uint16_t texture_page;
    std::uint8_t dfe;
    std::uint8_t dtd;
    std::uint8_t reserved1[0x5c - 0x18];
};

static_assert(sizeof(DrawEnvironment) == 0x5c, "DrawEnvironment must be 0x5c bytes");
static_assert(offsetof(DrawEnvironment, x0) == 0x00, "DrawEnvironment x0 offset");
static_assert(offsetof(DrawEnvironment, y0) == 0x02, "DrawEnvironment y0 offset");
static_assert(offsetof(DrawEnvironment, width) == 0x04, "DrawEnvironment width offset");
static_assert(offsetof(DrawEnvironment, height) == 0x06, "DrawEnvironment height offset");
static_assert(offsetof(DrawEnvironment, x1) == 0x08, "DrawEnvironment x1 offset");
static_assert(offsetof(DrawEnvironment, y1) == 0x0a, "DrawEnvironment y1 offset");
static_assert(offsetof(DrawEnvironment, texture_page) == 0x14, "DrawEnvironment page offset");
static_assert(offsetof(DrawEnvironment, dfe) == 0x16, "DrawEnvironment dfe offset");
static_assert(offsetof(DrawEnvironment, dtd) == 0x17, "DrawEnvironment dtd offset");
