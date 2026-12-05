#pragma once

#include <stddef.h>
#include <stdint.h>

struct GlobExtra {
    uint32_t offset, flags;
    unsigned char *image;
    unsigned char *palette;
    uint32_t color;
};

struct GlobFrameLinks {
    int32_t last;
    unsigned char **frames;
};

struct GXObFrame {
    uint32_t flags, word4, word8, word12;
    unsigned char *data;
    GlobFrameLinks *frames;
    GlobExtra **extras;
    unsigned char *hotspot_a;
    unsigned char *hotspot_b;
};

struct Glob {
    GXObFrame ***gxlob_anims;
    unsigned char **gxlob_scripts;
    uint32_t gxlob_version;
    int32_t gxlob_numAnims;
    int32_t *gxlob_numFrames;
    size_t group_count;
    size_t *frame_counts;
    unsigned char **sectors;
    const unsigned char *asset;
};

namespace gex {
Glob *build_glob(unsigned char **, const unsigned char *);
Glob *find_glob(const void *);
GXObFrame *glob_frame(Glob *, int32_t group, int32_t index);
void release_glob_runtime(unsigned char **);
} // namespace gex
