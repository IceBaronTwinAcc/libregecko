#include "gex/engine/archive_file.h"
#include "gex/engine/native_draw_cache.h"
#include "native_fixture_errors.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

extern "C" {
DrawCacheEntry gGraphicsDrawCacheClearTableSlot2[palette_cache_8bpp_slot_count];
DrawCacheEntry gGraphicsDrawCacheClearTableSlot3[palette_cache_4bpp_slot_count];
extern const char kStrGraphicsRuntimeInvalid8BppClutCache[] = "Invalid 8-bit palette cache slot %d\n";
extern const char kStrGraphicsRuntimeInvalidClutCacheSlotNumber[] = "Invalid 4-bit palette cache slot %d\n";
void assert_fail(const char *format, ...) {
    va_list arguments;
    va_start(arguments, format);
    std::vfprintf(stderr, format, arguments);
    va_end(arguments);
    throw InvalidCacheInput{};
}
void IMG_Unpack(void *, const void *, int);
}
void gex_debug_break() {
    std::abort();
}

bool test_native_cache_release() {
    alignas(void *) unsigned char storage[7]{};
    auto *header = storage + 1;
    unsigned char owner[2]{7, 0};
    bool ok = true;
    for (unsigned large = 0; large < 2; ++large) {
        auto *cache = large ? gGraphicsDrawCacheClearTableSlot2 : gGraphicsDrawCacheClearTableSlot3;
        const auto last = large ? palette_cache_8bpp_slot_count - 1 : palette_cache_4bpp_slot_count - 1;
        auto &entry = cache[last];
        entry.owner = owner;
        entry.next = cache;
        entry.prev = cache + 1;
        header[0] = static_cast<unsigned char>(large);
        header[1] = 0x5a;
        gex::write_archive_half(header + 2, static_cast<uint16_t>(last));
        image_cache_release_draw_entry(reinterpret_cast<char *>(header + 4));
        ok &= !entry.owner && entry.next == cache && entry.prev == cache + 1 && gex::archive_half(owner) == 7 &&
              header[1] == 0x5a && gex::archive_half(header + 2) == 0xffff;
        entry.owner = owner;
        image_cache_release_draw_entry(reinterpret_cast<char *>(header + 4));
        ok &= entry.owner == owner;
        gex::write_archive_half(header + 2, static_cast<uint16_t>(last + 1));
        try {
            image_cache_release_draw_entry(reinterpret_cast<char *>(header + 4));
            ok = false;
        } catch (const InvalidCacheInput &) {
            ok &= entry.owner == owner && gex::archive_half(header + 2) == last + 1;
        }
        entry.owner = nullptr;
    }
    unsigned char image_storage[21]{};
    auto *image = image_storage + 1;
    for (int index : {0, image_cache_slot_count - 1}) {
        auto &entry = gGraphicsDrawCacheClearTableSlot4[index];
        entry.owner = owner;
        entry.next = gGraphicsDrawCacheClearTableSlot4;
        entry.prev = gGraphicsDrawCacheClearTableSlot4 + 1;
        gex::write_archive_half(image + 18, static_cast<uint16_t>(index));
        image_cache_clear_linked_entry(image);
        ok &= !entry.owner && entry.next == gGraphicsDrawCacheClearTableSlot4 &&
              entry.prev == gGraphicsDrawCacheClearTableSlot4 + 1 && gex::archive_half(image + 18) == 0xffff &&
              gex::archive_half(owner) == 7;
        entry.owner = owner;
        image_cache_clear_linked_entry(image);
        ok &= entry.owner == owner;
        entry.owner = nullptr;
    }
    gex::write_archive_half(image + 18, image_cache_slot_count);
    try {
        image_cache_clear_linked_entry(image);
        ok = false;
    } catch (const InvalidCacheInput &) {
        ok &= gex::archive_half(image + 18) == image_cache_slot_count;
    }
    if (!ok)
        std::fputs("native palette release changed links or the packed owner slot\n", stderr);
    return ok;
}

bool test_native_unpack() {
    alignas(void *) unsigned char packet_storage[540]{}, output_storage[514]{};
    auto *packet = packet_storage + 1;
    auto *output = output_storage + 1;
    gex::write_archive_word(packet, 12);
    packet[4] = 2;
    packet[5] = 0x82;
    gex::write_archive_word(packet + 12, 0x01234567);
    gex::write_archive_word(packet + 16, 0x89abcdef);
    gex::write_archive_word(packet + 20, 0x76543210);
    IMG_Unpack(output, packet, 16);
    bool ok = gex::archive_word(output) == 0x01234567 && gex::archive_word(output + 4) == 0x89abcdef &&
              gex::archive_word(output + 8) == 0x76543210 && gex::archive_word(output + 12) == 0x76543210;
    packet[4] = 0x80;
    IMG_Unpack(output, packet, 512);
    for (unsigned i = 0; i < 512; i += 4)
        ok &= gex::archive_word(output + i) == 0x01234567;
    packet[4] = 0;
    for (unsigned i = 0; i < 128; ++i)
        gex::write_archive_word(packet + 12 + i * 4, 0x12340000 + i);
    IMG_Unpack(output, packet, 512);
    for (unsigned i = 0; i < 128; ++i)
        ok &= gex::archive_word(output + i * 4) == 0x12340000 + i;
    packet[4] = 0x82;
    const int bad_sizes[]{4, 2, -4};
    for (int size : bad_sizes) {
        gex::write_archive_word(output, 0xdeadbeef);
        try {
            IMG_Unpack(output, packet, size);
            ok = false;
        } catch (const InvalidCacheInput &) {
            ok &= gex::archive_word(output) == 0xdeadbeef;
        }
    }
    if (!ok)
        std::fputs("native image unpack tokens or output bounds differ\n", stderr);
    return ok;
}
