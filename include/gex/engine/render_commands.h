#pragma once

#include <cstddef>
#include <cstdint>

namespace gex {

constexpr std::uint8_t kOpcodeTexturedQuad = 0x2c;
constexpr std::uint8_t kOpcodeSolidRect = 0x60;
constexpr std::uint8_t kOpcodeAlphaRect = 0x61;
constexpr std::uint8_t kOpcodeSprite = 0x64;
constexpr std::uint8_t kOpcodeSolidDot = 0x68;
constexpr std::uint8_t kOpcodeSolidTile8 = 0x70;
constexpr std::uint8_t kOpcodeSolidTile16 = 0x78;
constexpr std::uint8_t kOpcodeDrawMode = 0xe1;
constexpr std::uint8_t kFlagSemiTransparent = 0x02;

struct DrawModeCommand {
    std::int32_t next_link;
    std::uint16_t mode;
    std::uint8_t flags;
    std::uint8_t opcode;
    std::uint32_t reserved;
};

struct SolidRectCommand {
    std::int32_t next_link;
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
    std::uint8_t opcode;
    std::int16_t x;
    std::int16_t y;
    std::int16_t width;
    std::int16_t height;
};

struct AlphaRectCommand {
    SolidRectCommand rect;
    std::uint32_t opacity;
};

struct SpriteCommand {
    std::int32_t next_link;
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
    std::uint8_t opcode;
    std::int16_t x;
    std::int16_t y;
    std::uint8_t u;
    std::uint8_t v;
    std::uint16_t clut;
    std::int16_t width;
    std::int16_t height;
};

struct TexturedQuadCommand {
    std::int32_t next_link;
    std::uint8_t red;
    std::uint8_t green;
    std::uint8_t blue;
    std::uint8_t opcode;
    std::int16_t x0, y0;
    std::uint8_t u0, v0;
    std::uint16_t clut;
    std::int16_t x1, y1;
    std::uint8_t u1, v1;
    std::uint16_t tpage;
    std::int16_t x2, y2;
    std::uint8_t u2, v2;
    std::uint16_t opacity; // Zero preserves the original blend mode.
    std::int16_t x3, y3;
    std::uint8_t u3, v3;
    std::uint16_t pad3;
};

static_assert(sizeof(DrawModeCommand) == 12, "DrawModeCommand must be 3 words");
static_assert(sizeof(SolidRectCommand) == 16, "SolidRectCommand must be 4 words");
static_assert(sizeof(AlphaRectCommand) == 20, "AlphaRectCommand must be 5 words");
static_assert(sizeof(SpriteCommand) == 20, "SpriteCommand must be 5 words");
static_assert(sizeof(TexturedQuadCommand) == 40, "TexturedQuadCommand must be 10 words");
constexpr auto kTexturedQuadOpacityOffset = offsetof(TexturedQuadCommand, opacity);

template <typename Command> inline void set_packet_color(Command &command, std::uint32_t color) {
    command.red = static_cast<std::uint8_t>(color);
    command.green = static_cast<std::uint8_t>(color >> 8);
    command.blue = static_cast<std::uint8_t>(color >> 16);
    command.opcode = static_cast<std::uint8_t>(color >> 24);
}

inline std::uint16_t rgb888_to_rgb555(std::uint8_t red, std::uint8_t green, std::uint8_t blue) {
    return static_cast<std::uint16_t>(((blue & 0xf8u) << 7) | ((green & 0xf8u) << 2) | (red >> 3));
}

} // namespace gex
