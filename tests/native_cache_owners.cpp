#include "gex/engine/native_draw_cache.h"
#include "gex/engine/tile_packet_links.h"
#include "gex/engine/vram_uploads.h"
#include "gex/engine/palette_source.h"

#include <cstdio>
#include <cstdlib>

extern "C" {
DrawCacheEntry gGraphicsDrawCacheClearTableSlot4[image_cache_slot_count];
DrawCacheEntry gGraphicsImageCacheRecordChainPointer, gGraphicsDrawCacheClearTableSlot5, gGraphicsDrawCacheClearTable;
CachePos gImageCacheCursor;
int16_t gImageCacheColumnMaxWidth;
signed char gCelDrawBufferIndex;
int gCelDrawBuffers[2];
int *gGraphicsGraphicsQueueSpriteDrawPacketsTable;
unsigned short gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag;
char kStrGraphicsRuntimeDRAWCacheInit[] = "Initializing image cache\n";
char kStrGraphicsRuntimeDRAWCacheClear[] = "Clearing image cache\n";
char kStrGraphicsRuntimeReservingSlot[] = "Evicted image at %d,%d\n";
extern const char kStrGraphicsRuntimeEmptyImageP[] = "Empty image %p\n";
extern const char kStrGraphicsRuntimeInvalidCacheSlotNumber[] = "Invalid image cache slot %d\n";
void draw_cache_initialize();
void draw_cache_clear(int);
void image_cache_evict_overlapping_slots(Rect16 *, int);
void image_cache_allocate_texture_rectangle(Rect16 *);
DrawCacheEntry *image_clean_one(unsigned char *);
DrawCacheEntry *image_operation(unsigned char *);
void IMG_Unpack(void *, const void *, int);
}

namespace {
unsigned uploads;
const void *uploaded_pixels[8];
bool uploaded_packed[8];
unsigned char scratch[256];
unsigned scratch_used;
} // namespace

void queue_vram_upload(Rect16, const void *pixels) {
    if (uploads < 8) {
        uploaded_pixels[uploads] = pixels;
        uploaded_packed[uploads] = false;
    }
    ++uploads;
}

void queue_packed_vram_upload(Rect16 rect, const unsigned char *pixels) {
    const auto index = uploads;
    queue_vram_upload(rect, pixels);
    if (index < 8)
        uploaded_packed[index] = true;
}

unsigned char *reserve_draw_bytes(unsigned count) {
    if (scratch_used + count > sizeof(scratch)) {
        std::fputs("native cache fixture exhausted draw storage\n", stderr);
        std::abort();
    }
    auto *result = scratch + scratch_used;
    scratch_used += count;
    return result;
}

bool test_native_cache_owners() {
    draw_cache_initialize();
    bool ok = true;
    alignas(void *) unsigned char storage[2][32]{};
    auto *first = storage[0] + 1;
    auto *second = storage[1] + 1;
    for (unsigned large = 0; large < 2; ++large) {
        first[0] = second[0] = static_cast<unsigned char>(large);
        gex::write_archive_half(first + 2, 0xffff);
        gex::write_archive_half(second + 2, 0xffff);
        uploads = 0;
        auto *head = large ? &gGraphicsDrawCacheClearTableSlot5 : &gGraphicsDrawCacheClearTable;
        auto *entries = large ? gGraphicsDrawCacheClearTableSlot2 : gGraphicsDrawCacheClearTableSlot3;
        const auto last = large ? palette_cache_8bpp_slot_count - 1 : palette_cache_4bpp_slot_count - 1;
        const auto id = select_tile_clean_one(first + 4, VramPixelEncoding::little_endian);
        ok &= uploads == 1 && uploaded_pixels[0] == first + 4 && uploaded_packed[0] &&
              gex::archive_half(first + 2) == last && head->next == entries + last &&
              entries[last].owner == first + 2 && id == entries[last].clut;
        ok &= select_tile_clean_one(first + 4, VramPixelEncoding::little_endian) == id && uploads == 1;
        auto &victim = entries[last];
        victim.prev->next = victim.next;
        victim.next->prev = victim.prev;
        victim.prev = head->prev;
        victim.next = head;
        head->prev->next = &victim;
        head->prev = &victim;
        select_tile_clean_one(second + 4, VramPixelEncoding::native);
        ok &= gex::archive_half(first + 2) == 0xffff && gex::archive_half(second + 2) == last &&
              entries[last].owner == second + 2 && uploads == 2 && !uploaded_packed[1] &&
              uploaded_pixels[1] == second + 4;
        draw_cache_clear(1);
        ok &= gex::archive_half(second + 2) == 0xffff && !entries[last].owner && head->next == entries &&
              head->prev == entries + last;
    }

    alignas(void *) unsigned char single_storage[96]{}, multi_storage[96]{};
    auto *single = single_storage + 1;
    auto *multi = multi_storage + 1;
    single[16] = multi[16] = 2;
    gex::write_archive_half(single + 18, 0xffff);
    gex::write_archive_half(multi + 18, 0xffff);
    gex::write_archive_half(single + 20, 36);
    single[22] = 8;
    single[23] = 2;
    gex::write_archive_half(multi + 20, 44);
    gex::write_archive_half(multi + 28, 52);
    multi[22] = multi[30] = 8;
    multi[23] = multi[31] = 2;
    uploads = 0;
    auto *one = image_clean_one(single);
    ok &= one == gGraphicsDrawCacheClearTableSlot4 + image_cache_slot_count - 1 && one->owner == single + 18 &&
          uploaded_pixels[0] == single + 36 && uploaded_packed[0] && uploads == 1;
    ok &= image_clean_one(single) == one && uploads == 1;
    auto *two = image_operation(multi);
    ok &= two == gGraphicsDrawCacheClearTableSlot4 + image_cache_slot_count - 2 && two->owner == multi + 18 &&
          uploaded_pixels[1] == multi + 44 && uploaded_pixels[2] == multi + 52 && uploaded_packed[1] &&
          uploaded_packed[2] && uploads == 3;
    auto *start = two->prev;
    ok &= image_operation(multi) == two && uploads == 3 && gGraphicsImageCacheRecordChainPointer.next == start &&
          start->next == two && two->next == one;
    Rect16 overlap{one->pos.x, one->pos.y, 1, 1};
    image_cache_evict_overlapping_slots(&overlap, 1);
    ok &=
        !one->owner && !one->next && !one->prev && gex::archive_half(single + 18) == 0xffff && two->owner == multi + 18;
    draw_cache_clear(0);
    ok &= gex::archive_half(single + 18) == 0xffff && gex::archive_half(multi + 18) == 0xffff && !one->owner &&
          !two->owner &&
          gGraphicsImageCacheRecordChainPointer.prev == gGraphicsDrawCacheClearTableSlot4 + image_cache_slot_count - 2;
    draw_cache_initialize();

    single[16] = multi[16] = 6;
    gex::write_archive_word(single + 36, 8);
    single[40] = 0x88;
    gex::write_archive_word(single + 44, 0x12345678);
    gex::write_archive_word(multi + 44, 8);
    multi[48] = 0x90;
    gex::write_archive_word(multi + 52, 0x76543210);
    scratch_used = 1;
    uploads = 0;
    image_clean_one(single);
    image_operation(multi);
    ok &= uploads == 3 && scratch_used == 97 && uploaded_pixels[0] == scratch + 1 &&
          uploaded_pixels[1] == scratch + 33 && uploaded_pixels[2] == scratch + 41 && uploaded_packed[0] &&
          uploaded_packed[1] && uploaded_packed[2];
    for (unsigned offset = 1; offset < 33; offset += 4)
        ok &= gex::archive_word(scratch + offset) == 0x12345678;
    for (unsigned offset = 33; offset < 97; offset += 4)
        ok &= gex::archive_word(scratch + offset) == 0x76543210;
    draw_cache_clear(1);
    draw_cache_initialize();
    gImageCacheCursor = {5, 255};
    gImageCacheColumnMaxWidth = 0;
    Rect16 rectangle{0, 0, 16, 32};
    image_cache_allocate_texture_rectangle(&rectangle);
    ok &= rectangle.x == 5 && rectangle.y == 256 && gImageCacheCursor.y == 288 && gImageCacheColumnMaxWidth == 16;
    rectangle.w = 70;
    image_cache_allocate_texture_rectangle(&rectangle);
    ok &= rectangle.x == 64 && rectangle.y == 0 && gImageCacheCursor.y == 32 && gImageCacheColumnMaxWidth == 70;
    gImageCacheCursor.y = 470;
    rectangle.w = 16;
    image_cache_allocate_texture_rectangle(&rectangle);
    ok &= rectangle.x == 134 && rectangle.y == 0 && gImageCacheCursor.y == 32 && gImageCacheColumnMaxWidth == 16;
    gImageCacheCursor = {32760, 479};
    gImageCacheColumnMaxWidth = 32;
    rectangle.w = 1;
    image_cache_allocate_texture_rectangle(&rectangle);
    ok &= rectangle.x == -32744 && rectangle.y == 0 && gImageCacheCursor.y == 32;
    draw_cache_initialize();
    if (!ok)
        std::fputs("native cache owner, LRU grouping or compressed image cursor differs\n", stderr);
    return ok;
}
