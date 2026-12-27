#pragma once

#include <stddef.h>
#include <stdint.h>
#include <cstring>

struct Rect16 {
    int16_t x, y, w, h;
};

enum class VramPixelEncoding { native, little_endian };

struct VramUpload {
    const void *next;
    Rect16 rect;
    const void *pixels;
    VramPixelEncoding encoding;
};

inline VramUpload read_vram_upload(const void *packet) {
    VramUpload upload;
    std::memcpy(&upload, packet, sizeof(upload));
    return upload;
}

void queue_vram_upload(Rect16 rect, const void *pixels);
void queue_packed_vram_upload(Rect16 rect, const unsigned char *pixels);
extern "C" int graphics_upload_vram_rectangle(Rect16 *, const void *);
void upload_packed_texture_pixels(const Rect16 &, const unsigned char *);
extern "C" void process_tile_data(void *entry, const void *tileData, const void *pixels, ptrdiff_t origin,
                                  unsigned int pixelFormat);
void submit_vram_uploads();
void reset_vram_uploads();
const void *first_vram_upload();
const void *last_vram_upload();
