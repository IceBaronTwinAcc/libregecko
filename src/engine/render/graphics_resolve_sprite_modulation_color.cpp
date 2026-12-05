#include "gex/engine/render_api.h"
#include "gex/types.h"

extern "C" u32 gGraphicsColorModulationTable[];

extern "C" u32 graphics_resolve_sprite_modulation_color(u32 color) {
    u32 entry;
    u32 value;

    if (color & 0x8000) {
        if ((u8)(color & 0xc0) == 0xc0)
            return gGraphicsGraphicsResolveSpriteModulationColorStateFlag;
        value = gGraphicsGraphicsResolveSpriteModulationColorStateFlag;
        value &= 0x00fefefe;
        value >>= 1;
        return value;
    }

    entry = gGraphicsColorModulationTable[(color & 0x1f00) >> 8];
    if (gGraphicsGraphicsResolveSpriteModulationColorStateFlag == 0x00808080)
        return entry;

    entry &= 0xff;

    value = (u32)gPaletteFadeInitialGreen * entry;
    value &= 0x7f80;
    value >>= 7;
    value <<= 8;

    u32 green = (u32)gPaletteFadeInitialRed * entry;
    green &= 0x7f80;
    green >>= 7;
    green <<= 16;

    u32 blue = (u32)gPaletteFadeInitialBlue * entry;
    blue &= 0x7f80;
    blue >>= 7;

    return value + green + blue;
}