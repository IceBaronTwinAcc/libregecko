#include "gex/engine/tile_packet_links.h"
#include "gex/platform/renderer.h"

namespace {
const void *upload_head;
void *upload_tail;

void queue_upload(Rect16 rect, const void *pixels, VramPixelEncoding encoding) {
    constexpr auto words = (sizeof(VramUpload) + sizeof(int) - 1) / sizeof(int);
    void *packet = reserve_draw_words(words);
    const VramUpload upload{nullptr, rect, pixels, encoding};
    __builtin_memcpy(packet, &upload, sizeof(upload));
    if (upload_tail) {
        const void *next = packet;
        __builtin_memcpy(upload_tail, &next, sizeof(next));
    } else {
        upload_head = packet;
    }
    upload_tail = packet;
}
} // namespace

const void *first_vram_upload() {
    return upload_head;
}
const void *last_vram_upload() {
    return upload_tail;
}

void reset_vram_uploads() {
    upload_head = nullptr;
    upload_tail = nullptr;
}

void queue_vram_upload(Rect16 rect, const void *pixels) {
    queue_upload(rect, pixels, VramPixelEncoding::native);
}

void queue_packed_vram_upload(Rect16 rect, const unsigned char *pixels) {
    queue_upload(rect, pixels, VramPixelEncoding::little_endian);
}

void submit_vram_uploads() {
    for (auto *packet = upload_head; packet;) {
        const auto upload = read_vram_upload(packet);
        gex_renderer_upload_vram(upload.rect, upload.pixels, upload.encoding);
        packet = upload.next;
    }
    reset_vram_uploads();
}

extern "C" int graphics_upload_vram_rectangle(Rect16 *rect, const void *pixels) {
    return gex_renderer_upload_vram(*rect, pixels, VramPixelEncoding::native);
}

void upload_packed_texture_pixels(const Rect16 &rect, const unsigned char *pixels) {
    gex_renderer_upload_vram(rect, pixels, VramPixelEncoding::little_endian);
}
