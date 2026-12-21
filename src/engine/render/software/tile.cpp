#include "gex/engine/graphics_storage.h"
#include "gex/engine/render_api.h"
#include "gex/engine/render_commands.h"
#include "gex/engine/tile_packet_links.h"

// --- tile_dispatch_draw_packet ---
struct TileCommand {
    unsigned int header;
    unsigned char red, green, blue, opcode;
    short x, y, width, height;
    unsigned short reserved[3];
    unsigned short texture;
};

typedef void (*TileDraw)(void *);

void rasterize_alpha_rect(int, int, unsigned int, int, int, unsigned int);

extern "C" {

extern unsigned char gTileDrawMode;
extern unsigned char gTileDrawModeFlags;
extern unsigned int gTileQuadAlpha;
extern TileDraw gGraphicsOpaqueTileDrawHandlers[4], gGraphicsTransparentTileDrawHandlers[4];
void draw_tile_layer_one_inner(const void *, int);
void draw_tile_layer_two_inner(const void *, int);
void draw_tile_layer_three_inner(const void *, int);
void draw_text_background_box(int, int, unsigned int, int, int, int);
}

extern "C" void inner_graphics_tiles(TileCommand *command) {
    unsigned char opcode = command->opcode;
    unsigned int transparency = opcode & gex::kFlagSemiTransparent;
    switch (opcode) {
    case gex::kOpcodeTexturedQuad:
    case gex::kOpcodeTexturedQuad | gex::kFlagSemiTransparent: {
        const auto *quad = reinterpret_cast<const gex::TexturedQuadCommand *>(command);
        unsigned int texture = quad->tpage;
        auto *palette = (unsigned char *)gPaletteDataPtr + ((texture & 15) << 7);
        gTileSourcePalette = palette;
        if (texture & 0x10)
            gTileSourcePalette = palette + 0x80000;
        unsigned char mode = (unsigned char)((texture >> 7) & 3);
        gTileDrawMode = mode;
        gTileQuadAlpha = (quad->opacity != 0 && quad->opacity < 255) ? quad->opacity : 255;
        switch (mode) {
        case 0:
            draw_tile_layer_one_inner(command, transparency);
            break;
        case 1:
            draw_tile_layer_two_inner(command, transparency);
            break;
        case 2:
            draw_tile_layer_three_inner(command, transparency);
            break;
        case 3:
            // The original executes INT3 here.
            break;
        }
        gTileQuadAlpha = 255;
        return;
    }
    case gex::kOpcodeAlphaRect: {
        const auto *alpha = reinterpret_cast<const gex::AlphaRectCommand *>(command);
        const auto &rect = alpha->rect;
        const auto color = gex::rgb888_to_rgb555(rect.red, rect.green, rect.blue);
        rasterize_alpha_rect(rect.x, rect.y, rect.width, rect.height, color, alpha->opacity);
        return;
    }
    case gex::kOpcodeSolidRect:
    case gex::kOpcodeSolidRect | gex::kFlagSemiTransparent: {
        const auto *rect = reinterpret_cast<const gex::SolidRectCommand *>(command);
        unsigned short colour = gex::rgb888_to_rgb555(rect->red, rect->green, rect->blue);
        draw_text_background_box(rect->x, rect->y, rect->width, rect->height, colour, transparency);
        return;
    }
    case gex::kOpcodeSprite:
    case gex::kOpcodeSprite | gex::kFlagSemiTransparent:
        if (transparency)
            gGraphicsTransparentTileDrawHandlers[gTileDrawMode](command);
        else
            gGraphicsOpaqueTileDrawHandlers[gTileDrawMode](command);
        return;
    case gex::kOpcodeSolidDot:
    case gex::kOpcodeSolidDot | gex::kFlagSemiTransparent:
        draw_text_background_box(command->x, command->y, 1, 1,
                                 gex::rgb888_to_rgb555(command->red, command->green, command->blue), transparency);
        return;
    case gex::kOpcodeSolidTile8:
    case gex::kOpcodeSolidTile8 | gex::kFlagSemiTransparent:
        draw_text_background_box(command->x, command->y, 8, 8,
                                 gex::rgb888_to_rgb555(command->red, command->green, command->blue), transparency);
        return;
    case gex::kOpcodeSolidTile16:
    case gex::kOpcodeSolidTile16 | gex::kFlagSemiTransparent:
        draw_text_background_box(command->x, command->y, 16, 16,
                                 gex::rgb888_to_rgb555(command->red, command->green, command->blue), transparency);
        return;
    case gex::kOpcodeDrawMode: {
        const auto *drawMode = reinterpret_cast<const gex::DrawModeCommand *>(command);
        unsigned int texture = drawMode->mode_words[0] & 0x1ff;
        auto *palette = (unsigned char *)gPaletteDataPtr + ((texture & 15) << 7);
        gTileSourcePalette = palette;
        if (texture & 0x10)
            gTileSourcePalette = palette + 0x80000;
        gTileDrawMode = (unsigned char)(texture >> 7);
        gTileDrawModeFlags = (drawMode->mode_words[0] & 0x30) ? 0x30 : 0;
        return;
    }
    }
}

// --- tile_draw_packet_chain ---
extern "C" {
struct TileCommand;
extern "C" void inner_graphics_tiles(TileCommand *);

static unsigned tile_packet_word_stride(const int *packet) {
    const auto *command = reinterpret_cast<const TileCommand *>(packet);
    switch (command->opcode) {
    case gex::kOpcodeTexturedQuad:
    case gex::kOpcodeTexturedQuad | gex::kFlagSemiTransparent:
        return 10;
    case gex::kOpcodeSprite:
    case gex::kOpcodeSprite | gex::kFlagSemiTransparent:
        return 5;
    case gex::kOpcodeAlphaRect:
        return sizeof(gex::AlphaRectCommand) / sizeof(int);
    case gex::kOpcodeSolidRect:
    case gex::kOpcodeSolidRect | gex::kFlagSemiTransparent:
        return 4;
    case gex::kOpcodeDrawMode:
        return 3;
    default:
        return 0;
    }
}

extern "C" void tile_draw_packet_chain(int firstLink) {
    for (auto *packet = tile_packet_at(firstLink); packet; packet = tile_packet_at(*packet))
        inner_graphics_tiles(reinterpret_cast<TileCommand *>(packet));
}

extern "C" void tile_draw_packet_chain_full_step(int firstLink) {
    for (auto *packet = tile_packet_at(firstLink); packet; packet = tile_packet_at(*packet)) {
        const unsigned stride = tile_packet_word_stride(packet);
        auto *dispatch = packet;
        if (stride != 0 && packet >= gex::draw_packets + stride) {
            auto *candidate = packet - stride;
            if (reinterpret_cast<const TileCommand *>(candidate)->opcode ==
                reinterpret_cast<const TileCommand *>(packet)->opcode)
                dispatch = candidate;
        }
        inner_graphics_tiles(reinterpret_cast<TileCommand *>(dispatch));
    }
}
}
