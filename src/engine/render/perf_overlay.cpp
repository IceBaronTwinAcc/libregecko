#include "gex/engine/perf_overlay.h"

#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/player_api.h"
#include "gex/game/settings.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#ifdef __DREAMCAST__
#include <arch/timer.h>
#else
#include <chrono>
#endif

namespace gex {

const std::uint8_t kPerfOverlayGlyphs[kPerfOverlayGlyphCount][kPerfOverlayGlyphHeight] = {
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
    {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}, // 2
    {0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E}, // 3
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, // .
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, // F
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, // P
    {0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E}, // S
    {0x00, 0x00, 0x1A, 0x15, 0x15, 0x15, 0x15}, // m
    {0x00, 0x00, 0x0F, 0x10, 0x0E, 0x01, 0x1E}, // s
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, // X
    {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}, // Y
    {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, // -
    {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, // %
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
};

namespace {

constexpr std::uint64_t kSampleWindowUs = 250000u;

bool g_was_enabled = false;
std::uint64_t g_last_us = 0;
std::uint32_t g_frames = 0;
std::uint64_t g_accum_wait_us = 0;
PerfOverlaySnapshot g_state{};

int glyph_index(char ch) {
    if (const char *p = std::strchr(kPerfOverlayGlyphChars, ch))
        return static_cast<int>(p - kPerfOverlayGlyphChars);
    return -1;
}

std::uint16_t argb_to_rgb555(std::uint32_t argb) {
    const unsigned r = ((argb >> 16) & 0xFFu) >> 3;
    const unsigned g = ((argb >> 8) & 0xFFu) >> 3;
    const unsigned b = (argb & 0xFFu) >> 3;
    return static_cast<std::uint16_t>(r | (g << 5) | (b << 10));
}

void draw_line_rgb555(std::uint16_t *fb, int width, int height, int pitch, const char *text, std::size_t len, int y,
                      std::uint16_t color) {
    const int text_w = static_cast<int>(len) * kPerfOverlayCharStep;
    int cx = (width - text_w) / 2;
    for (std::size_t i = 0; i < len; ++i) {
        const int g = glyph_index(text[i]);
        if (g >= 0) {
            for (int row = 0; row < kPerfOverlayGlyphHeight; ++row) {
                const std::uint8_t bits = kPerfOverlayGlyphs[g][row];
                const int sy = y + row + 1;
                if (sy >= 0 && sy < height) {
                    auto *dst = fb + sy * pitch;
                    for (int col = 0; col < kPerfOverlayGlyphWidth; ++col) {
                        if (bits & (0x10u >> col)) {
                            const int sx = cx + col + 2;
                            if (sx >= 0 && sx < width)
                                dst[sx] = 0;
                        }
                    }
                }
            }
            for (int row = 0; row < kPerfOverlayGlyphHeight; ++row) {
                const std::uint8_t bits = kPerfOverlayGlyphs[g][row];
                const int py = y + row;
                if (py >= 0 && py < height) {
                    auto *dst = fb + py * pitch;
                    for (int col = 0; col < kPerfOverlayGlyphWidth; ++col) {
                        if (bits & (0x10u >> col)) {
                            const int px = cx + col + 1;
                            if (px >= 0 && px < width)
                                dst[px] = color;
                        }
                    }
                }
            }
        }
        cx += kPerfOverlayCharStep;
    }
}

void draw_line_rgb32(std::uint32_t *fb, int width, int height, int pitch, const char *text, std::size_t len, int y,
                     std::uint32_t color) {
    const int text_w = static_cast<int>(len) * kPerfOverlayCharStep;
    int cx = (width - text_w) / 2;
    for (std::size_t i = 0; i < len; ++i) {
        const int g = glyph_index(text[i]);
        if (g >= 0) {
            for (int row = 0; row < kPerfOverlayGlyphHeight; ++row) {
                const std::uint8_t bits = kPerfOverlayGlyphs[g][row];
                const int sy = y + row + 1;
                if (sy >= 0 && sy < height) {
                    auto *dst = fb + sy * pitch;
                    for (int col = 0; col < kPerfOverlayGlyphWidth; ++col) {
                        if (bits & (0x10u >> col)) {
                            const int sx = cx + col + 2;
                            if (sx >= 0 && sx < width)
                                dst[sx] = 0xFF000000u;
                        }
                    }
                }
            }
            for (int row = 0; row < kPerfOverlayGlyphHeight; ++row) {
                const std::uint8_t bits = kPerfOverlayGlyphs[g][row];
                const int py = y + row;
                if (py >= 0 && py < height) {
                    auto *dst = fb + py * pitch;
                    for (int col = 0; col < kPerfOverlayGlyphWidth; ++col) {
                        if (bits & (0x10u >> col)) {
                            const int px = cx + col + 1;
                            if (px >= 0 && px < width)
                                dst[px] = color;
                        }
                    }
                }
            }
        }
        cx += kPerfOverlayCharStep;
    }
}

void format_location(char *out, std::size_t cap) {
    out[0] = '\0';
    if (gLevelLoadedLevelIndex >= 0 && gLevelLoadedLevelIndex == gCurrentLevelIndex && gLevelTileDrawingEnabled &&
        gBlockAnims && gBlockAnims->map && gPlayerObject) {
        std::snprintf(out, cap, "L%d X%d Y%d CX%d CY%d", gLevelLoadedLevelIndex,
                      static_cast<int>(gPlayerObject->gob_xpos >> 16),
                      static_cast<int>(gPlayerObject->gob_ypos >> 16), gLevelM1PlayLevelStateFlag >> 16,
                      gLevelM1PlayLevelStateFlagSlot3 >> 16);
    }
}

} // namespace

std::uint64_t perf_overlay_now_us() {
#ifdef __DREAMCAST__
    return timer_us_gettime64();
#else
    using namespace std::chrono;
    return static_cast<std::uint64_t>(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
#endif
}

void perf_overlay_reset() {
    g_was_enabled = false;
    g_last_us = 0;
    g_frames = 0;
    g_accum_wait_us = 0;
    g_state = {};
    std::snprintf(g_state.line1, sizeof(g_state.line1), "0.0FPS 0.0ms 0%%");
    g_state.line1_argb = 0xFFFFFFFFu;
}

void perf_overlay_add_wait_us(std::uint64_t wait_us) {
    if (gex_settings_perf_overlay_enabled())
        g_accum_wait_us += wait_us;
}

void perf_overlay_sample_window(std::uint32_t frames, std::uint64_t dt_us, std::uint64_t wait_us, bool fps60) {
    if (frames == 0 || dt_us == 0)
        return;
    const std::uint32_t fps_x10 =
        static_cast<std::uint32_t>((static_cast<std::uint64_t>(frames) * 10000000u) / dt_us);
    const std::uint32_t ft_x10 =
        static_cast<std::uint32_t>((dt_us * 10u + static_cast<std::uint64_t>(frames) * 500u) /
                                   (static_cast<std::uint64_t>(frames) * 1000u));
    const std::uint64_t clamped_wait = std::min(wait_us, dt_us);
    const std::uint64_t active_us = dt_us - clamped_wait;
    const unsigned load_pct = std::min(100u, static_cast<unsigned>((active_us * 100u + dt_us / 2u) / dt_us));

    g_state.fps_x10 = fps_x10;
    g_state.frame_time_x10 = ft_x10;
    g_state.load_pct = load_pct;
    std::snprintf(g_state.line1, sizeof(g_state.line1), "%u.%uFPS %u.%ums %u%%",
                  static_cast<unsigned>(fps_x10 / 10u), static_cast<unsigned>(fps_x10 % 10u),
                  static_cast<unsigned>(ft_x10 / 10u), static_cast<unsigned>(ft_x10 % 10u), load_pct);

    const std::uint32_t good_fps = fps60 ? 500u : 280u;
    const std::uint32_t warn_fps = fps60 ? 280u : 200u;
    if (fps_x10 >= good_fps)
        g_state.line1_argb = 0xFFFFFFFFu;
    else if (fps_x10 >= warn_fps)
        g_state.line1_argb = 0xFFFFFF60u;
    else
        g_state.line1_argb = 0xFFFF6060u;
}

void perf_overlay_on_frame() {
    if (!gex_settings_perf_overlay_enabled()) {
        g_was_enabled = false;
        return;
    }
    const std::uint64_t now = perf_overlay_now_us();
    if (!g_was_enabled) {
        g_was_enabled = true;
        g_last_us = now;
        g_frames = 0;
        g_accum_wait_us = 0;
        g_state = {};
        std::snprintf(g_state.line1, sizeof(g_state.line1), "0.0FPS 0.0ms 0%%");
        g_state.line1_argb = 0xFFFFFFFFu;
        return;
    }
    ++g_frames;
    if (now <= g_last_us)
        return;
    const std::uint64_t dt_us = now - g_last_us;
    if (dt_us < kSampleWindowUs)
        return;
    perf_overlay_sample_window(g_frames, dt_us, g_accum_wait_us, gex_settings_framerate_60() != 0);
    g_last_us = now;
    g_frames = 0;
    g_accum_wait_us = 0;
}

PerfOverlaySnapshot perf_overlay_snapshot() {
    PerfOverlaySnapshot snap = g_state;
    snap.enabled = gex_settings_perf_overlay_enabled() != 0;
    if (!snap.enabled)
        return snap;
    if (snap.line1[0] == '\0')
        std::snprintf(snap.line1, sizeof(snap.line1), "0.0FPS 0.0ms 0%%");
    format_location(snap.line2, sizeof(snap.line2));
    return snap;
}

void perf_overlay_draw_rgb555(std::uint16_t *fb, int width, int height, int pitch) {
    if (!fb || width <= 0 || height <= 0 || !gex_settings_perf_overlay_enabled())
        return;
    const PerfOverlaySnapshot snap = perf_overlay_snapshot();
    const std::size_t len1 = std::strlen(snap.line1);
    if (len1 == 0)
        return;
    const std::size_t len2 = std::strlen(snap.line2);
    const int box_w = static_cast<int>(std::max(len1, len2)) * kPerfOverlayCharStep + 6;
    const int box_x = (width - box_w) / 2;
    constexpr int kBoxY = 2;
    const int box_h = len2 ? 21 : 11;

    const int x0 = std::max(0, box_x);
    const int x1 = std::min(width, box_x + box_w);
    const int y0 = std::max(0, kBoxY);
    const int y1 = std::min(height, kBoxY + box_h);
    // ~60% dark backdrop pill matching Dreamcast's 0x98000000u overlay.
    constexpr unsigned kKeep = 104u;
    for (int y = y0; y < y1; ++y) {
        auto *row = fb + y * pitch;
        for (int x = x0; x < x1; ++x) {
            const unsigned p = row[x];
            const unsigned r = ((p & 31u) * kKeep) >> 8;
            const unsigned g = (((p >> 5) & 31u) * kKeep) >> 8;
            const unsigned b = (((p >> 10) & 31u) * kKeep) >> 8;
            row[x] = static_cast<std::uint16_t>(r | (g << 5) | (b << 10));
        }
    }

    draw_line_rgb555(fb, width, height, pitch, snap.line1, len1, kBoxY + 2, argb_to_rgb555(snap.line1_argb));
    if (len2)
        draw_line_rgb555(fb, width, height, pitch, snap.line2, len2, kBoxY + 12, 0x7FFFu);
}

void perf_overlay_draw_rgb32(std::uint32_t *fb, int width, int height, int pitch) {
    if (!fb || width <= 0 || height <= 0 || !gex_settings_perf_overlay_enabled())
        return;
    const PerfOverlaySnapshot snap = perf_overlay_snapshot();
    const std::size_t len1 = std::strlen(snap.line1);
    if (len1 == 0)
        return;
    const std::size_t len2 = std::strlen(snap.line2);
    const int box_w = static_cast<int>(std::max(len1, len2)) * kPerfOverlayCharStep + 6;
    const int box_x = (width - box_w) / 2;
    constexpr int kBoxY = 10;
    const int box_h = len2 ? 21 : 11;

    const int x0 = std::max(0, box_x);
    const int x1 = std::min(width, box_x + box_w);
    const int y0 = std::max(0, kBoxY);
    const int y1 = std::min(height, kBoxY + box_h);
    constexpr unsigned kKeep = 104u;
    for (int y = y0; y < y1; ++y) {
        auto *row = fb + y * pitch;
        for (int x = x0; x < x1; ++x) {
            const std::uint32_t p = row[x];
            const unsigned r = (((p >> 16) & 0xFFu) * kKeep) >> 8;
            const unsigned g = (((p >> 8) & 0xFFu) * kKeep) >> 8;
            const unsigned b = ((p & 0xFFu) * kKeep) >> 8;
            row[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }

    draw_line_rgb32(fb, width, height, pitch, snap.line1, len1, kBoxY + 2, snap.line1_argb);
    if (len2)
        draw_line_rgb32(fb, width, height, pitch, snap.line2, len2, kBoxY + 12, 0xFFFFFFFFu);
}

} // namespace gex
