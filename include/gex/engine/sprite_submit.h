#pragma once

#include <stdint.h>
#include "gex/engine/vram_uploads.h"

extern "C" void graphics_operation_primary(char *, int16_t, int16_t, void *palette, uint32_t color, uint32_t flags,
                                           int16_t, int16_t, VramPixelEncoding paletteEncoding);
