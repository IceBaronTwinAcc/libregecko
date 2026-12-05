#pragma once

#include "gex/engine/block_requests.h"

namespace gex {
struct ParallaxArchive {
    unsigned char **sectors;
    unsigned char *first;
    int32_t index;
};

constexpr unsigned parallax_capacity = 8;
extern ParallaxArchive parallax_archives[parallax_capacity];
} // namespace gex

extern "C" {
void PAR_LoadParallaxs(int, gex::ParallaxArchive *);
unsigned char *PAR_ResolveParallax(unsigned char **, uint32_t);
void PAR_DrawParallax(unsigned char **, unsigned char *, int, int);
void PAR_FreeParallaxs(unsigned char **);
void background_draw_visible_parts(unsigned char *, const unsigned char *, int, int);
}
