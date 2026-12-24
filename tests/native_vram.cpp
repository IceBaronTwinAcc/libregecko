#include "gex/engine/vram_uploads.h"
#include "gex/engine/render_api.h"
#include "gex/engine/perf_overlay.h"
#include "gex/platform/video.h"

#include <cstdio>
#include <cstdlib>
#include <initializer_list>

namespace {
int arena[128];
unsigned used = 1;
uint16_t vram[512 * 1024];
struct InvalidRectangle {};
unsigned mode_calls, avi_calls, music_calls, freeze_calls;
} // namespace

extern "C" {
uint16_t *gPaletteDataPtr = vram;
uint16_t *gFramebufferPtr = vram;
int gGraphicsRenderMode = 0;
int gGraphicsViewportWidth = 320;
int gGraphicsFramebufferWidth = 320;
int gGraphicsRedrawRequested;
unsigned char gGraphicsFrameRedrawPending;
unsigned char gPaletteFadeInitialRed, gPaletteFadeInitialGreen, gPaletteFadeInitialBlue;
int gVideoCooperativeModeState, gGameIsPaused;
void *gVideoAviWindowHandle;
void GamePause();
void video_apply_display_mode(int mode) {
    if (mode != 2)
        std::abort();
    ++mode_calls;
}
void video_resume_avi() {
    ++avi_calls;
}
void music_clear_stream_wait_flag() {
    ++music_calls;
}
void game_clear_freeze_state() {
    ++freeze_calls;
}
void assert_fail(const char *, ...) {
    throw InvalidRectangle{};
}
void tile_draw_packet_chain(int) {
    std::abort();
}
void tile_draw_packet_chain_full_step(int) {
    std::abort();
}
int gex_present_frame(const uint16_t *) {
    std::abort();
}
int gex_present_frame_sized(const uint16_t *, int) {
    std::abort();
}
bool gex_present_rgb32_frame(const uint32_t *, int, int) {
    std::abort();
}
}

namespace gex {
void perf_overlay_on_frame() {
    std::abort();
}
void perf_overlay_draw_rgb555(std::uint16_t *, int, int, int) {
    std::abort();
}
void perf_overlay_draw_rgb32(std::uint32_t *, int, int, int) {
    std::abort();
}
} // namespace gex

void gex_debug_break() {
    std::abort();
}

int *reserve_draw_words(unsigned words) {
    if (words > sizeof(arena) / sizeof(arena[0]) - used)
        std::abort();
    auto *result = arena + used;
    used += words;
    return result;
}

int main() {
    uint16_t native[]{0x1234, 0x2345, 0x3456, 0x4567};
    const unsigned char original[]{0x78, 0x56, 0x89, 0x67, 0x9a, 0x78, 0xab, 0x89};
    unsigned char packed[9]{};
    __builtin_memcpy(packed + 1, original, sizeof(original));
    queue_vram_upload({0, 0, 2, 2}, native);
    const auto *first = first_vram_upload();
    queue_packed_vram_upload({2, 0, 2, 2}, packed + 1);
    auto first_upload = read_vram_upload(first);
    auto last_upload = read_vram_upload(last_vram_upload());
    bool ok = first_upload.next == last_vram_upload() && !last_upload.next &&
              first_upload.encoding == VramPixelEncoding::native &&
              last_upload.encoding == VramPixelEncoding::little_endian && first_upload.pixels == native &&
              last_upload.pixels == packed + 1;
    native[0] = 0x7c00;
    packed[1] = 0xbc;
    packed[2] = 0x9a;
    submit_vram_uploads();
    ok &= !first_vram_upload() && !last_vram_upload() && vram[0] == 0x7c00 && vram[1] == 0x2345 &&
          vram[1024] == 0x3456 && vram[1025] == 0x4567 && vram[2] == 0x9abc && vram[3] == 0x6789 &&
          vram[1026] == 0x789a && vram[1027] == 0x89ab;
    queue_packed_vram_upload({0, 2, 2, 2}, packed + 1);
    reset_vram_uploads();
    submit_vram_uploads();
    ok &= !first_vram_upload() && !last_vram_upload() && vram[2048] == 0;
    Rect16 empty{1024, 512, 0, 0};
    ok &= graphics_upload_vram_rectangle(&empty, nullptr) == 1;
    upload_packed_texture_pixels({1023, 511, 1, 1}, packed + 1);
    ok &= vram[512 * 1024 - 1] == 0x9abc;
    for (auto invalid : {Rect16{-1, 0, 1, 1}, Rect16{0, 0, -1, 1}, Rect16{0, -1, 1, 1}, Rect16{0, 0, 1, -1},
                         Rect16{1023, 0, 2, 1}, Rect16{0, 511, 1, 2}}) {
        try {
            graphics_upload_vram_rectangle(&invalid, native);
            ok = false;
        } catch (const InvalidRectangle &) {
        }
    }
    for (auto &pixel : vram)
        pixel = 0x5a5a;
    gVideoCooperativeModeState = 1;
    GamePause();
    ok &= mode_calls == 1 && music_calls == 1 && freeze_calls == 1 && !avi_calls && gGameIsPaused;
    for (unsigned row = 0; row < 512; ++row)
        for (unsigned column = 0; column < 1024; ++column)
            ok &= vram[row * 1024 + column] == (row < 240 && column < 320 ? 0 : 0x5a5a);
    GamePause();
    ok &= mode_calls == 1 && music_calls == 1 && freeze_calls == 1;
    gGameIsPaused = 0;
    gVideoAviWindowHandle = &arena[0];
    vram[0] = 0x1234;
    GamePause();
    ok &= vram[0] == 0x1234 && mode_calls == 2 && avi_calls == 1 && music_calls == 1 && freeze_calls == 1 &&
          gGameIsPaused;
    if (!ok)
        std::fputs("native VRAM queue encoding, deferred reads or reset differs\n", stderr);
    return ok ? 0 : 1;
}
