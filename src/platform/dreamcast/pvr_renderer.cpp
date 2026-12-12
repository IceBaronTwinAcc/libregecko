#include "dc_platform.h"

#include "gex/engine/archive_file.h"
#include "gex/engine/graphics_storage.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"

extern "C" short gMenuPauseControlKeys[];
#include "gex/engine/unaligned.h"
#include "gex/game/level_api.h"
#include "gex/game/object.h"
#include "gex/game/player_api.h"
#include "gex/game/settings.h"
#include "gex/platform/renderer.h"

#include <arch/timer.h>
#include <dc/pvr.h>
#include <dc/sq.h>
#include <dc/video.h>
#include <kos/dbgio.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace gex::dc {
namespace {

constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 240;
constexpr float kInv256 = 1.0f / 256.0f;
constexpr int kAtlasPtW = 512;
constexpr int kAtlasPtH = 512;
constexpr float kInvAtlasPtW = 1.0f / static_cast<float>(kAtlasPtW);
constexpr float kInvAtlasPtH = 1.0f / static_cast<float>(kAtlasPtH);
constexpr int kAtlasTrW = 512;
constexpr int kAtlasTrH = 256;
constexpr float kInvAtlasTrW = 1.0f / static_cast<float>(kAtlasTrW);
constexpr float kInvAtlasTrH = 1.0f / static_cast<float>(kAtlasTrH);
constexpr std::size_t kAtlasTableSize = 2048;
constexpr int kNumAtlasShelves = 6;
constexpr int kAtlasShelfHeights[kNumAtlasShelves] = {16, 32, 48, 64, 96, 128};

// Precomputed Morton-order twiddle tables (512 bytes each; fits easily in SH-4 16 KB D-cache).
// PowerVR2 Morton order: bit 0 = y0, bit 1 = x0, bit 2 = y1, bit 3 = x1, ...
std::uint16_t g_twiddle_y[256];
std::uint16_t g_twiddle_x[256];
std::uint16_t g_twiddle_y_half[256];
std::uint16_t g_twiddle_x_half[256];
bool g_twiddle_ready = false;

void init_twiddle_tables() {
    if (g_twiddle_ready)
        return;
    for (unsigned i = 0; i < 256; ++i) {
        std::uint16_t bits = 0;
        for (unsigned b = 0; b < 8; ++b) {
            if (i & (1u << b))
                bits |= static_cast<std::uint16_t>(1u << (b * 2));
        }
        g_twiddle_y[i] = bits;
        g_twiddle_x[i] = static_cast<std::uint16_t>(bits << 1);
        g_twiddle_y_half[i] = static_cast<std::uint16_t>(bits >> 1);
        g_twiddle_x_half[i] = bits;
    }
    g_twiddle_ready = true;
}

inline std::uint16_t ps1_to_argb1555(std::uint16_t c) {
    if (c == 0)
        return 0;
    return static_cast<std::uint16_t>(0x8000u | ((c & 0x001Fu) << 10) | (c & 0x03E0u) | ((c >> 10) & 0x001Fu));
}

inline std::uint16_t ps1_to_argb4444(std::uint16_t c, bool semi) {
    if (c == 0)
        return 0;
    const std::uint16_t r4 = static_cast<std::uint16_t>((c >> 1) & 0x0Fu);
    const std::uint16_t g4 = static_cast<std::uint16_t>((c >> 6) & 0x0Fu);
    const std::uint16_t b4 = static_cast<std::uint16_t>((c >> 11) & 0x0Fu);
    const std::uint16_t a4 = (semi && (c & 0x8000u)) ? 0x8000u : 0xF000u;
    return static_cast<std::uint16_t>(a4 | (r4 << 8) | (g4 << 4) | b4);
}

inline std::uint32_t ps1_to_argb8888(std::uint16_t c, bool semi) {
    if (c == 0)
        return 0;
    const std::uint32_t r5 = c & 0x001Fu;
    const std::uint32_t g5 = (c >> 5) & 0x001Fu;
    const std::uint32_t b5 = (c >> 10) & 0x001Fu;
    const std::uint32_t r8 = (r5 << 3) | (r5 >> 2);
    const std::uint32_t g8 = (g5 << 3) | (g5 >> 2);
    const std::uint32_t b8 = (b5 << 3) | (b5 >> 2);
    const std::uint32_t a8 = (semi && (c & 0x8000u)) ? 0x80u : 0xFFu;
    return (a8 << 24) | (r8 << 16) | (g8 << 8) | b8;
}

inline std::uint32_t clut_offset_8bpp(std::uint16_t clut) {
    const std::uint32_t offset = (static_cast<std::uint32_t>(clut) << 4) & 0x7FFF0u;
    const std::uint32_t max_off = static_cast<std::uint32_t>(gex::vram.size() - 256u);
    return offset <= max_off ? offset : max_off;
}

inline std::uint32_t pack_textured_argb(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const unsigned rr = r >= 0x80 ? 255u : static_cast<unsigned>(r) * 2u;
    const unsigned gg = g >= 0x80 ? 255u : static_cast<unsigned>(g) * 2u;
    const unsigned bb = b >= 0x80 ? 255u : static_cast<unsigned>(b) * 2u;
    return (static_cast<std::uint32_t>(a) << 24) | (rr << 16) | (gg << 8) | bb;
}

// PowerVR2 offset/specular color for PS1 overbright modulation (> 0x80 = 1.0x .. 2.0x).
inline std::uint32_t pack_textured_oargb(std::uint8_t r, std::uint8_t g, std::uint8_t b) {
    const unsigned rr = r > 0x80 ? (r == 0xFF ? 255u : static_cast<unsigned>(r - 0x80) * 2u) : 0u;
    const unsigned gg = g > 0x80 ? (g == 0xFF ? 255u : static_cast<unsigned>(g - 0x80) * 2u) : 0u;
    const unsigned bb = b > 0x80 ? (b == 0xFF ? 255u : static_cast<unsigned>(b - 0x80) * 2u) : 0u;
    return (rr << 16) | (gg << 8) | bb;
}

inline std::uint32_t pack_solid_argb(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    return (static_cast<std::uint32_t>(a) << 24) | (static_cast<std::uint32_t>(r) << 16) |
           (static_cast<std::uint32_t>(g) << 8) | static_cast<std::uint32_t>(b);
}

// Compact 32-byte-aligned draw command (JM-4: keep hot state cache-line aligned, 2 exact 32-byte lines).
struct alignas(32) DrawCmd {
    std::int16_t x[4];
    std::int16_t y[4];
    std::uint16_t u[4];
    std::uint16_t v[4];
    std::uint16_t tpage;
    std::uint16_t clut;
    std::uint32_t argb;
    std::uint32_t oargb;
    std::uint8_t blend_mode;
    std::uint8_t flags; // bit 0: textured, bit 1: semi_transparent
    std::uint16_t order_index;
    std::int16_t step_dx;
    std::int16_t step_dy;
};
static_assert(sizeof(DrawCmd) == 64, "DrawCmd should span an exact multiple of 32-byte SH-4 cache lines");

constexpr std::uint8_t kFlagTextured = 1u << 0;
constexpr std::uint8_t kFlagSemiTransparent = 1u << 1;

struct TexturePageSlot {
    pvr_ptr_t vram_addr[2]{nullptr, nullptr};
    std::uint64_t dirty_mask[2][4]{{0, 0, 0, 0}, {0, 0, 0, 0}}; // 256 bits = 16x16 grid of 16x16-pixel Morton blocks
    std::uint32_t buf_last_frame[2]{0, 0};                      // 1-based frame stamp when buffer was submitted to PVR
    std::uint32_t last_used_frame{0};
    std::uint8_t active_buf{0};
    std::uint8_t mode{0}; // 0=4bpp, 1=8bpp, 2=15bpp
};

// 32-byte aligned staging buffer for twiddling dirty VRAM pages/blocks (32 KB; avoids 64 KB static arrays per JM-5).
alignas(32) std::uint8_t g_twiddle_stage_4bpp[32768];
alignas(32) std::uint16_t g_atlas_row_stage[256];

void twiddle_block_4bpp_to_stage(int page_x, int page_y, int bx, int by, std::uint8_t *stage_128) {
    const std::uint8_t *vram_bytes = reinterpret_cast<const std::uint8_t *>(gex::vram.data());
    const std::size_t base_row_byte =
        static_cast<std::size_t>(page_y * 256 + by * 16) * 2048u + static_cast<std::size_t>(page_x) * 128u +
        static_cast<std::size_t>(bx) * 8u;
    for (int y = 0; y < 16; y += 2) {
        const std::uint8_t *row0 = vram_bytes + base_row_byte + static_cast<std::size_t>(y) * 2048u;
        const std::uint8_t *row1 = row0 + 2048u;
        const std::uint16_t ty_pair = g_twiddle_y_half[y];
        for (int x = 0; x < 16; x += 2) {
            const std::uint8_t p0 = row0[x >> 1];
            const std::uint8_t p1 = row1[x >> 1];
            const std::uint16_t idx0 = static_cast<std::uint16_t>(ty_pair | g_twiddle_x_half[x]);
            const std::uint16_t idx1 = static_cast<std::uint16_t>(ty_pair | g_twiddle_x_half[x + 1]);
            stage_128[idx0] = static_cast<std::uint8_t>((p0 & 0x0Fu) | ((p1 & 0x0Fu) << 4));
            stage_128[idx1] = static_cast<std::uint8_t>((p0 >> 4) | (p1 & 0xF0u));
        }
    }
}

void twiddle_block_8bpp_to_stage(int page_x, int page_y, int bx, int by, std::uint8_t *stage_256) {
    const std::uint8_t *vram_bytes = reinterpret_cast<const std::uint8_t *>(gex::vram.data());
    const std::size_t base_row_byte =
        static_cast<std::size_t>(page_y * 256 + by * 16) * 2048u + static_cast<std::size_t>(page_x) * 128u;
    const int max_cols = std::min(256, (16 - page_x) * 128);
    const int x_base = bx * 16;
    const int x_end = std::min(16, std::max(0, max_cols - x_base));
    if (x_end < 16)
        std::memset(stage_256, 0, 256u);
    for (int y = 0; y < 16; ++y) {
        const std::uint8_t *row = vram_bytes + base_row_byte + static_cast<std::size_t>(y) * 2048u + x_base;
        const std::uint16_t ty = g_twiddle_y[y];
        for (int x = 0; x < x_end; ++x)
            stage_256[ty | g_twiddle_x[x]] = row[x];
    }
}

void twiddle_block_15bpp_to_stage(int page_x, int page_y, int bx, int by, std::uint16_t *stage_256) {
    const int base_x = page_x * 64 + bx * 16;
    const int base_y = page_y * 256 + by * 16;
    const int x_end = std::min(16, std::max(0, gex::vram_pitch - base_x));
    if (x_end < 16)
        std::memset(stage_256, 0, 512u);
    for (int y = 0; y < 16; ++y) {
        const std::uint16_t *row = gex::vram.data() + static_cast<std::size_t>(base_y + y) * gex::vram_pitch + base_x;
        const std::uint16_t ty = g_twiddle_y[y];
        for (int x = 0; x < x_end; ++x)
            stage_256[ty | g_twiddle_x[x]] = ps1_to_argb1555(row[x]);
    }
}

void twiddle_page_4bpp(int page_x, int page_y, pvr_ptr_t dst) {
    const std::uint8_t *vram_bytes = reinterpret_cast<const std::uint8_t *>(gex::vram.data());
    const std::size_t base_row_byte = static_cast<std::size_t>(page_y * 256) * 2048u + static_cast<std::size_t>(page_x) * 128u;
    for (int y = 0; y < 256; y += 2) {
        const std::uint8_t *row0 = vram_bytes + base_row_byte + static_cast<std::size_t>(y) * 2048u;
        const std::uint8_t *row1 = row0 + 2048u;
        const std::uint16_t ty_pair = g_twiddle_y_half[y];
        for (int x = 0; x < 256; x += 2) {
            const std::uint8_t p0 = row0[x >> 1];
            const std::uint8_t p1 = row1[x >> 1];
            // Even x -> low nibble of PS1 byte; odd x -> high nibble of PS1 byte.
            // In PowerVR2 PAL4BPP: even y -> low nibble, odd y -> high nibble of twiddled byte.
            const std::uint16_t idx0 = static_cast<std::uint16_t>(ty_pair | g_twiddle_x_half[x]);
            const std::uint16_t idx1 = static_cast<std::uint16_t>(ty_pair | g_twiddle_x_half[x + 1]);
            g_twiddle_stage_4bpp[idx0] = static_cast<std::uint8_t>((p0 & 0x0Fu) | ((p1 & 0x0Fu) << 4));
            g_twiddle_stage_4bpp[idx1] = static_cast<std::uint8_t>((p0 >> 4) | (p1 & 0xF0u));
        }
    }
    sq_cpy(dst, g_twiddle_stage_4bpp, sizeof(g_twiddle_stage_4bpp));
}

void twiddle_page_8bpp(int page_x, int page_y, pvr_ptr_t dst) {
    // Twiddle in four 128x128 Morton quadrants (16 KB each) using g_twiddle_stage_4bpp (zero heap alloc).
    const std::uint8_t *vram_bytes = reinterpret_cast<const std::uint8_t *>(gex::vram.data());
    const std::size_t base_row_byte = static_cast<std::size_t>(page_y * 256) * 2048u + static_cast<std::size_t>(page_x) * 128u;
    const int max_cols = std::min(256, (16 - page_x) * 128);
    auto *dst_bytes = reinterpret_cast<std::uint8_t *>(dst);
    for (int qx = 0; qx < 2; ++qx) {
        const int x_base = qx * 128;
        const int x_end = std::min(128, std::max(0, max_cols - x_base));
        for (int qy = 0; qy < 2; ++qy) {
            const int y_base = qy * 128;
            if (x_end < 128)
                std::memset(g_twiddle_stage_4bpp, 0, 16384u);
            for (int y = 0; y < 128; ++y) {
                const std::uint8_t *row = vram_bytes + base_row_byte + static_cast<std::size_t>(y_base + y) * 2048u + x_base;
                const std::uint16_t ty = g_twiddle_y[y];
                for (int x = 0; x < x_end; ++x)
                    g_twiddle_stage_4bpp[ty | g_twiddle_x[x]] = row[x];
            }
            const std::size_t quad = static_cast<std::size_t>((qx << 1) | qy);
            sq_cpy(dst_bytes + quad * 16384u, g_twiddle_stage_4bpp, 16384u);
        }
    }
}

void twiddle_page_15bpp(int page_x, int page_y, pvr_ptr_t dst) {
    // Twiddle in four 128x128 Morton quadrants (32 KB each) using g_twiddle_stage_4bpp (zero heap alloc).
    const int base_x = page_x * 64;
    const int base_y = page_y * 256;
    const int max_w = std::min(256, gex::vram_pitch - base_x);
    auto *stage16 = reinterpret_cast<std::uint16_t *>(g_twiddle_stage_4bpp);
    auto *dst_bytes = reinterpret_cast<std::uint8_t *>(dst);
    for (int qx = 0; qx < 2; ++qx) {
        const int x_base = qx * 128;
        const int x_end = std::min(128, std::max(0, max_w - x_base));
        for (int qy = 0; qy < 2; ++qy) {
            const int y_base = qy * 128;
            if (x_end < 128)
                std::memset(stage16, 0, 32768u);
            for (int y = 0; y < 128; ++y) {
                const std::uint16_t *row =
                    gex::vram.data() + static_cast<std::size_t>(base_y + y_base + y) * gex::vram_pitch + base_x + x_base;
                const std::uint16_t ty = g_twiddle_y[y];
                for (int x = 0; x < x_end; ++x)
                    stage16[ty | g_twiddle_x[x]] = ps1_to_argb1555(row[x]);
            }
            const std::size_t quad = static_cast<std::size_t>((qx << 1) | qy);
            sq_cpy(dst_bytes + quad * 32768u, stage16, 32768u);
        }
    }
}

class DreamcastPvrRenderer final : public RendererBackend {
  public:
    DreamcastPvrRenderer() {
        init_twiddle_tables();
        // ARGB8888 palette format gives full 5-5-5 PS1 color depth + exact 8-bit alpha at full speed with PVR_FILTER_NONE.
        pvr_set_pal_format(PVR_PAL_ARGB8888);
        pvr_set_bg_color(0.0f, 0.0f, 0.0f);
        PVR_SET(0x011cu, 0x80u); // PowerVR2 PT_ALPHA_REF: punch-through threshold = 0x80.
        clut_row_gen_.fill(1u);
        clut_slot_gen_.fill(1u);
        vram_cell_gen_.fill(1u);
        init_header_templates();
        init_perf_hud();
        op_cmds_.reserve(256);
        pt_cmds_.reserve(2048);
        tr_cmds_.reserve(512);
        gex_renderer_set_viewport_width(gex_settings_get()->aspect_ratio == GEX_ASPECT_16_9 ? 398 : 320);
    }

    ~DreamcastPvrRenderer() override {
        release_pause_backdrop();
        reset_vram();
        if (loading_card_vram_) {
            pvr_mem_free(loading_card_vram_);
            loading_card_vram_ = nullptr;
        }
        if (pause_banner_vram_) {
            pvr_mem_free(pause_banner_vram_);
            pause_banner_vram_ = nullptr;
        }
        if (hud_font_vram_) {
            pvr_mem_free(hud_font_vram_);
            hud_font_vram_ = nullptr;
        }
    }

    bool uses_direct_submission() const override {
        return true;
    }

    void capture_pause_backdrop() override {
        pause_backdrop_vram_ = pvr_mem_malloc(512u * 256u * sizeof(std::uint16_t));
        if (!pause_backdrop_vram_) {
            std::fputs("Unable to allocate Dreamcast pause backdrop\n", stderr);
            return;
        }
        wait_for_pvr_idle();
        vid_waitvbl();
        // Read scanout through the linear framebuffer aperture.
        const auto *src = static_cast<volatile const std::uint32_t *>(vram_l);
        auto *dst = static_cast<volatile std::uint32_t *>(pause_backdrop_vram_);
        for (int y = 0; y < kScreenHeight; ++y)
            for (int x = 0; x < kScreenWidth / 2; ++x)
                dst[y * 256 + x] = src[y * (kScreenWidth / 2) + x];
    }

    void restore_pause_backdrop(unsigned brightness, unsigned overlay_alpha, unsigned overlay_brightness) override {
        pause_backdrop_brightness_ = (brightness * 255 + 128) >> 8;
        pause_overlay_alpha_ = (overlay_alpha * 255 + 128) >> 8;
        pause_overlay_brightness_ = (overlay_brightness * 255 + 128) >> 8;
    }

    void release_pause_backdrop() override {
        if (pause_backdrop_vram_) {
            wait_for_pvr_idle();
            pvr_mem_free(pause_backdrop_vram_);
            pause_backdrop_vram_ = nullptr;
        }
    }

    void draw_rgb32_backdrop(const uint32_t *pixels, int width, int height, bool upload) override {
        if (!pixels || width <= 0 || height <= 0 || width > 512 || height > 256 || (width & 1) != 0)
            return;
        if (!rgb565_overlay_vram_) {
            rgb565_overlay_vram_ = pvr_mem_malloc(512u * 256u * sizeof(std::uint16_t));
            if (!rgb565_overlay_vram_)
                return;
            upload = true;
        }
        if (upload) {
            wait_for_pvr_idle();
            auto clamp_u8 = [](int v) -> std::uint8_t {
                return static_cast<std::uint8_t>(v < 0 ? 0 : (v > 255 ? 255 : v));
            };
            /* Pack 24-bit 0x00RRGGBB into PowerVR2 UYVY (PVR_TXRFMT_YUV422) using 32-bit VRAM writes. */
            auto *dst_base = reinterpret_cast<volatile std::uint32_t *>(rgb565_overlay_vram_);
            for (int y = 0; y < height; ++y) {
                const uint32_t *src = pixels + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
                volatile std::uint32_t *dst = dst_base + static_cast<std::size_t>(y) * 256u;
                for (int x = 0; x < width; x += 2) {
                    const uint32_t p0 = src[x];
                    const uint32_t p1 = src[x + 1];
                    const int r0 = static_cast<int>((p0 >> 16) & 0xFFu);
                    const int g0 = static_cast<int>((p0 >> 8) & 0xFFu);
                    const int b0 = static_cast<int>(p0 & 0xFFu);
                    const int r1 = static_cast<int>((p1 >> 16) & 0xFFu);
                    const int g1 = static_cast<int>((p1 >> 8) & 0xFFu);
                    const int b1 = static_cast<int>(p1 & 0xFFu);

                    const int y0 = (77 * r0 + 150 * g0 + 29 * b0 + 128) >> 8;
                    const int y1 = (77 * r1 + 150 * g1 + 29 * b1 + 128) >> 8;
                    const int rm = (r0 + r1) >> 1;
                    const int gm = (g0 + g1) >> 1;
                    const int bm = (b0 + b1) >> 1;
                    const int u = ((-43 * rm - 85 * gm + 128 * bm + 128) >> 8) + 128;
                    const int v = ((128 * rm - 107 * gm - 21 * bm + 128) >> 8) + 128;

                    const std::uint32_t w0 = static_cast<std::uint32_t>((clamp_u8(y0) << 8) | clamp_u8(u));
                    const std::uint32_t w1 = static_cast<std::uint32_t>((clamp_u8(y1) << 8) | clamp_u8(v));
                    dst[x >> 1] = w0 | (w1 << 16);
                }
            }
        }
        backdrop_w_ = width;
        backdrop_h_ = height;
        backdrop_active_ = true;
    }

    void clear_rgb32_backdrop() override {
        backdrop_active_ = false;
        saved_backdrop_active_ = false;
        if (rgb565_overlay_vram_) {
            wait_for_pvr_idle();
            pvr_mem_free(rgb565_overlay_vram_);
            rgb565_overlay_vram_ = nullptr;
        }
    }

    void draw_rgb555_card(const uint16_t *argb1555, int width, int height, int dst_x, int dst_y) override {
        if (!argb1555 || width <= 0 || height <= 0 || width > 256 || height > 32)
            return;
        if (!loading_card_vram_) {
            loading_card_vram_ = pvr_mem_malloc(256u * 32u * sizeof(std::uint16_t));
            if (!loading_card_vram_)
                return;
            loading_card_uploaded_ = false;
        }
        if (!loading_card_uploaded_ || loading_card_w_ != width || loading_card_h_ != height) {
            wait_for_pvr_idle();
            auto *dst_base = reinterpret_cast<volatile std::uint32_t *>(loading_card_vram_);
            for (int y = 0; y < 32; ++y) {
                volatile std::uint32_t *dst = dst_base + static_cast<std::size_t>(y) * 128u;
                if (y < height) {
                    const uint16_t *src = argb1555 + static_cast<std::size_t>(y) * static_cast<std::size_t>(width);
                    for (int x = 0; x < 256; x += 2) {
                        const std::uint16_t p0 = (x < width) ? src[x] : 0u;
                        const std::uint16_t p1 = (x + 1 < width) ? src[x + 1] : 0u;
                        dst[x >> 1] = static_cast<std::uint32_t>(p0) | (static_cast<std::uint32_t>(p1) << 16);
                    }
                } else {
                    for (int x = 0; x < 128; ++x)
                        dst[x] = 0u;
                }
            }
            loading_card_uploaded_ = true;
        }
        op_cmds_.clear();
        pt_cmds_.clear();
        tr_cmds_.clear();
        saved_op_.clear();
        saved_pt_.clear();
        saved_tr_.clear();
        backdrop_active_ = false;
        saved_backdrop_active_ = false;
        draw_order_ = 0;
        loading_card_x_ = dst_x;
        loading_card_y_ = dst_y;
        loading_card_w_ = width;
        loading_card_h_ = height;
        loading_card_active_ = true;
    }

    bool upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding /*encoding*/) override {
        if (rect.x < 0 || rect.y < 0 || rect.w < 0 || rect.h < 0 ||
            rect.x + rect.w > gex::vram_pitch || rect.y + rect.h > gex::vram_height)
            return false;
        if (!rect.w || !rect.h)
            return true;

        // SH-4 is little-endian, so both VramPixelEncoding::little_endian and ::native are
        // identical little-endian 16-bit words; skip invalidation when bytes are unchanged.
        const auto *src = static_cast<const unsigned char *>(pixels);
        const std::size_t row_bytes = static_cast<std::size_t>(rect.w) * sizeof(std::uint16_t);
        bool changed = false;
        for (int row = 0; row < rect.h; ++row) {
            auto *dst = gex::vram.data() + static_cast<std::size_t>(rect.y + row) * gex::vram_pitch + rect.x;
            if (std::memcmp(dst, src, row_bytes) != 0) {
                std::memcpy(dst, src, row_bytes);
                changed = true;
            }
            src += row_bytes;
        }
        if (!changed)
            return true;

        prepared_for_current_frame_ = false;

        // CLUT uploads live at y >= 480 as 1-row 16- or 256-entry strips; avoid invalidating full
        // 64x256 texture pages when only palette rows change (e.g. during fades or palette animations).
        const bool is_clut_only = (rect.y >= 480 && rect.h == 1 && (rect.w == 16 || rect.w == 256));
        const int rx0 = rect.x;
        const int rx1 = rect.x + rect.w - 1;
        const int ry0 = rect.y;
        const int ry1 = rect.y + rect.h - 1;
        if (!is_clut_only) {
            // Update 16-word x 16-row VRAM cell generations for UV-scoped atlas invalidation.
            const int cx0 = rx0 >> 4;
            const int cx1 = rx1 >> 4;
            const int cy0 = ry0 >> 4;
            const int cy1 = ry1 >> 4;
            for (int cy = cy0; cy <= cy1; ++cy) {
                const std::size_t row_base = static_cast<std::size_t>(cy) * 64u;
                for (int cx = cx0; cx <= cx1; ++cx)
                    ++vram_cell_gen_[row_base + static_cast<std::size_t>(cx)];
            }

            // Mark only the touched 16x16 Morton blocks in already-allocated PVR texture pages.
            const int py0 = ry0 >> 8;
            const int py1 = ry1 >> 8;
            const int col0 = rx0 >> 6;
            const int col1 = rx1 >> 6;
            auto mark_dirty_blocks = [&](TexturePageSlot &slot, int bx0, int bx1, int by0, int by1) {
                const std::uint32_t xmask = ((1u << (bx1 - bx0 + 1)) - 1u) << bx0;
                for (int by = by0; by <= by1; ++by) {
                    const int word = by >> 2;
                    const int shift = (by & 3) * 16;
                    const std::uint64_t bits = static_cast<std::uint64_t>(xmask) << shift;
                    if (slot.vram_addr[0])
                        slot.dirty_mask[0][word] |= bits;
                    if (slot.vram_addr[1])
                        slot.dirty_mask[1][word] |= bits;
                }
            };
            for (int py = py0; py <= py1; ++py) {
                const int by0 = std::max(0, (ry0 - py * 256) >> 4);
                const int by1 = std::min(15, (ry1 - py * 256) >> 4);
                // 4bpp pages: 1 column (64 words = 256 px), 4 words per 16px block.
                for (int px = col0; px <= col1; ++px) {
                    auto &slot = pages_[0][py * 16 + px];
                    if (slot.vram_addr[0] || slot.vram_addr[1]) {
                        const int bx0 = std::max(0, (rx0 - px * 64) >> 2);
                        const int bx1 = std::min(15, (rx1 - px * 64) >> 2);
                        mark_dirty_blocks(slot, bx0, bx1, by0, by1);
                    }
                }
                // 8bpp pages: 2 columns (128 words = 256 px), 8 words per 16px block.
                const int p8_lo = std::max(0, col0 - 1);
                for (int px = p8_lo; px <= col1; ++px) {
                    auto &slot = pages_[1][py * 16 + px];
                    if (slot.vram_addr[0] || slot.vram_addr[1]) {
                        const int bx0 = std::max(0, (rx0 - px * 64) >> 3);
                        const int bx1 = std::min(15, (rx1 - px * 64) >> 3);
                        if (bx0 <= bx1)
                            mark_dirty_blocks(slot, bx0, bx1, by0, by1);
                    }
                }
                // 15bpp pages: 4 columns (256 words = 256 px), 16 words per 16px block.
                const int p15_lo = std::max(0, col0 - 3);
                for (int px = p15_lo; px <= col1; ++px) {
                    auto &slot = pages_[2][py * 16 + px];
                    if (slot.vram_addr[0] || slot.vram_addr[1]) {
                        const int bx0 = std::max(0, (rx0 - px * 64) >> 4);
                        const int bx1 = std::min(15, (rx1 - px * 64) >> 4);
                        if (bx0 <= bx1)
                            mark_dirty_blocks(slot, bx0, bx1, by0, by1);
                    }
                }
            }
        }
        const int cslot0 = rx0 >> 4;
        const int cslot1 = rx1 >> 4;
        for (int row = 0; row < rect.h; ++row) {
            const int y = rect.y + row;
            if (y >= 480) {
                const std::size_t base = static_cast<std::size_t>(y - 480) * 64u;
                for (int s = cslot0; s <= cslot1; ++s)
                    ++clut_slot_gen_[base + static_cast<std::size_t>(s)];
            } else {
                ++clut_row_gen_[static_cast<std::size_t>(y)];
            }
        }
        return true;
    }

    void reset_vram() override {
        wait_for_pvr_idle();
        for (auto &mode_slots : pages_) {
            for (auto &slot : mode_slots) {
                for (int b = 0; b < 2; ++b) {
                    if (slot.vram_addr[b]) {
                        pvr_mem_free(slot.vram_addr[b]);
                        slot.vram_addr[b] = nullptr;
                    }
                    slot.dirty_mask[b][0] = slot.dirty_mask[b][1] = slot.dirty_mask[b][2] = slot.dirty_mask[b][3] = 0;
                    slot.buf_last_frame[b] = 0;
                }
                slot.active_buf = 0;
            }
        }
        for (int i = 0; i < 2; ++i) {
            if (atlas_pt_.vram[i]) {
                pvr_mem_free(atlas_pt_.vram[i]);
                atlas_pt_.vram[i] = nullptr;
            }
            if (atlas_tr_.vram[i]) {
                pvr_mem_free(atlas_tr_.vram[i]);
                atlas_tr_.vram[i] = nullptr;
            }
        }
        reset_atlas_cache(atlas_pt_);
        reset_atlas_cache(atlas_tr_);
        if (rgb565_overlay_vram_) {
            pvr_mem_free(rgb565_overlay_vram_);
            rgb565_overlay_vram_ = nullptr;
        }
        backdrop_active_ = false;
        saved_backdrop_active_ = false;
        for (auto &b : pal4_cache_)
            b.valid = false;
        for (auto &b : pal8_cache_)
            b.valid = false;
        prepared_for_current_frame_ = false;
    }

    void submit_packet_chain(int /*first_link*/) override {
        // Direct submission is enabled; packet chains are bypassed.
    }

    void set_viewport(const RenderViewport &vp) override {
        viewport_ = vp;
    }

    void begin_frame() override {
        op_cmds_.clear();
        pt_cmds_.clear();
        tr_cmds_.clear();
        backdrop_active_ = false;
        prepared_for_current_frame_ = false;
        draw_order_ = 0;
    }

    void clear_framebuffer() override {
        // PowerVR2 clears tiles automatically each frame via background plane.
    }

    void draw_solid_rect(const SolidRectDraw &draw) override {
        if (draw.width <= 0 || draw.height <= 0)
            return;
        DrawCmd cmd{};
        const std::int16_t x0 = draw.x;
        const std::int16_t y0 = draw.y;
        const std::int16_t x1 = static_cast<std::int16_t>(draw.x + draw.width);
        const std::int16_t y1 = static_cast<std::int16_t>(draw.y + draw.height);
        cmd.x[0] = x0; cmd.y[0] = y0;
        cmd.x[1] = x1; cmd.y[1] = y0;
        cmd.x[2] = x0; cmd.y[2] = y1;
        cmd.x[3] = x1; cmd.y[3] = y1;
        cmd.blend_mode = draw.blend_mode;
        const std::uint8_t alpha = draw.semi_transparent ? 0x80 : draw.opacity;
        const bool translucent = alpha != 255;
        cmd.flags = translucent ? kFlagSemiTransparent : 0;
        cmd.order_index = draw_order_++;
        cmd.argb = pack_solid_argb(draw.red, draw.green, draw.blue, alpha);
        if (translucent)
            tr_cmds_.push_back(cmd);
        else
            op_cmds_.push_back(cmd);
    }

    void draw_sprite(const SpriteDraw &draw) override {
        if (draw.width <= 0 || draw.height <= 0)
            return;
        DrawCmd cmd{};
        const std::int16_t x0 = draw.x;
        const std::int16_t y0 = draw.y;
        const std::int16_t x1 = static_cast<std::int16_t>(draw.x + draw.width);
        const std::int16_t y1 = static_cast<std::int16_t>(draw.y + draw.height);
        cmd.x[0] = x0; cmd.y[0] = y0;
        cmd.x[1] = x1; cmd.y[1] = y0;
        cmd.x[2] = x0; cmd.y[2] = y1;
        cmd.x[3] = x1; cmd.y[3] = y1;
        const std::uint16_t u0 = draw.u;
        const std::uint16_t v0 = draw.v;
        const std::uint16_t u1 = static_cast<std::uint16_t>(std::min(256, static_cast<int>(draw.u) + draw.width));
        const std::uint16_t v1 = static_cast<std::uint16_t>(std::min(256, static_cast<int>(draw.v) + draw.height));
        cmd.u[0] = u0; cmd.v[0] = v0;
        cmd.u[1] = u1; cmd.v[1] = v0;
        cmd.u[2] = u0; cmd.v[2] = v1;
        cmd.u[3] = u1; cmd.v[3] = v1;
        cmd.tpage = draw.tpage;
        cmd.clut = draw.clut;
        cmd.blend_mode = draw.blend_mode;
        cmd.step_dx = draw.step_dx;
        cmd.step_dy = draw.step_dy;
        const int mode = (draw.tpage >> 7) & 3;
        // Route all semi-transparent draws directly to TR_POLY without inspecting gex::vram
        // (queued palette uploads haven't flushed yet when draw_sprite is called).
        const bool needs_tr = draw.semi_transparent;
        cmd.flags = (draw.textured ? kFlagTextured : 0) | (needs_tr ? kFlagSemiTransparent : 0);
        cmd.order_index = draw_order_++;
        // For paletted textured TR draws, per-pixel alpha comes from ARGB8888 CLUT (0x00/0x80/0xFF), so vertex alpha stays 0xFF.
        const std::uint8_t alpha = (needs_tr && (!draw.textured || mode >= 2)) ? 0x80 : 0xFF;
        cmd.argb = draw.textured ? pack_textured_argb(draw.red, draw.green, draw.blue, alpha)
                                 : pack_solid_argb(draw.red, draw.green, draw.blue, alpha);
        cmd.oargb = draw.textured ? pack_textured_oargb(draw.red, draw.green, draw.blue) : 0u;
        if (needs_tr)
            tr_cmds_.push_back(cmd);
        else if (draw.textured)
            pt_cmds_.push_back(cmd);
        else
            op_cmds_.push_back(cmd);
        prepared_for_current_frame_ = false;
    }

    void draw_textured_quad(const TexturedQuadDraw &draw) override {
        if ((draw.x[0] == draw.x[1] && draw.x[0] == draw.x[2] && draw.x[0] == draw.x[3]) ||
            (draw.y[0] == draw.y[1] && draw.y[0] == draw.y[2] && draw.y[0] == draw.y[3]))
            return;
        DrawCmd cmd{};
        for (int i = 0; i < 4; ++i) {
            cmd.x[i] = draw.x[i];
            cmd.y[i] = draw.y[i];
            cmd.u[i] = draw.u[i];
            cmd.v[i] = draw.v[i];
        }
        cmd.tpage = draw.tpage;
        cmd.clut = draw.clut;
        cmd.blend_mode = draw.blend_mode;
        cmd.step_dx = draw.step_dx;
        cmd.step_dy = draw.step_dy;
        const int mode = (draw.tpage >> 7) & 3;
        const bool needs_tr = draw.semi_transparent;
        cmd.flags = kFlagTextured | (needs_tr ? kFlagSemiTransparent : 0);
        cmd.order_index = draw_order_++;
        const std::uint8_t alpha = (needs_tr && mode >= 2) ? 0x80 : 0xFF;
        cmd.argb = pack_textured_argb(draw.red, draw.green, draw.blue, alpha);
        cmd.oargb = pack_textured_oargb(draw.red, draw.green, draw.blue);
        if (needs_tr)
            tr_cmds_.push_back(cmd);
        else
            pt_cmds_.push_back(cmd);
        prepared_for_current_frame_ = false;
    }

    int present_half_step() override {
        if (loading_card_active_ || viewport_.freeze_frame ||
            (!backdrop_active_ && op_cmds_.empty() && pt_cmds_.empty() && tr_cmds_.empty()))
            return 0;
        // Submitted coordinates are already at the engine's exact half-step positions;
        // present() adds (step_dx, step_dy) to advance to the full-step positions.
        const int ok = submit_scene(op_cmds_, pt_cmds_, tr_cmds_, backdrop_active_, false, false);
        prepared_for_current_frame_ = (ok != 0);
        return ok;
    }

    int present() override {
        if (loading_card_active_) {
            loading_card_active_ = false;
            prepared_for_current_frame_ = false;
            return submit_loading_card();
        }
        const bool skip_prepare = (!viewport_.freeze_frame && prepared_for_current_frame_);
        prepared_for_current_frame_ = false;
        const auto &op = viewport_.freeze_frame ? saved_op_ : op_cmds_;
        const auto &pt = viewport_.freeze_frame ? saved_pt_ : pt_cmds_;
        const auto &tr = viewport_.freeze_frame ? saved_tr_ : tr_cmds_;
        const bool draw_backdrop = viewport_.freeze_frame ? saved_backdrop_active_ : backdrop_active_;
        const int ok = submit_scene(op, pt, tr, draw_backdrop, true, skip_prepare);
        if (!viewport_.freeze_frame) {
            saved_op_.swap(op_cmds_);
            saved_pt_.swap(pt_cmds_);
            saved_tr_.swap(tr_cmds_);
            saved_backdrop_active_ = backdrop_active_;
            op_cmds_.clear();
            pt_cmds_.clear();
            tr_cmds_.clear();
            backdrop_active_ = false;
            draw_order_ = 0;
            gex_renderer_set_viewport_width(gex_settings_get()->aspect_ratio == GEX_ASPECT_16_9 ? 398 : 320);
        }
        return ok;
    }

  private:
    void submit_backdrop(bool foreground = false) {
        const bool paused = pause_backdrop_vram_ != nullptr;
        if (!paused && (!rgb565_overlay_vram_ || backdrop_w_ <= 0 || backdrop_h_ <= 0))
            return;
        pvr_poly_cxt_t cxt;
        pvr_poly_hdr_t hdr;
        const int format = paused ? PVR_TXRFMT_RGB565 : PVR_TXRFMT_YUV422;
        pvr_poly_cxt_txr(&cxt, foreground ? PVR_LIST_TR_POLY : PVR_LIST_OP_POLY,
                         format | PVR_TXRFMT_NONTWIDDLED, 512, 256,
                         paused ? pause_backdrop_vram_ : rgb565_overlay_vram_, PVR_FILTER_NONE);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.txr.env = PVR_TXRENV_MODULATE;
        if (foreground) {
            cxt.gen.alpha = PVR_ALPHA_ENABLE;
            cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
            cxt.txr.alpha = PVR_TXRALPHA_DISABLE;
            cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
            cxt.blend.src = PVR_BLEND_SRCALPHA;
            cxt.blend.dst = PVR_BLEND_INVSRCALPHA;
        }
        pvr_poly_compile(&hdr, &cxt);

        const unsigned fr = gPaletteFadeInitialBlue >= 0x80 ? 255u : static_cast<unsigned>(gPaletteFadeInitialBlue) * 2u;
        const unsigned fg =
            gPaletteFadeInitialGreen >= 0x80 ? 255u : static_cast<unsigned>(gPaletteFadeInitialGreen) * 2u;
        const unsigned fb = gPaletteFadeInitialRed >= 0x80 ? 255u : static_cast<unsigned>(gPaletteFadeInitialRed) * 2u;
        const std::uint32_t argb =
            foreground ? (pause_overlay_alpha_ << 24) | (pause_overlay_brightness_ * 0x010101u)
                       : 0xFF000000u | (paused ? pause_backdrop_brightness_ * 0x010101u : (fr << 16) | (fg << 8) | fb);

        const float fb_w = static_cast<float>(viewport_.framebuffer_width > 320 ? viewport_.framebuffer_width : 320);
        const float sx = static_cast<float>(kScreenWidth) / fb_w;
        const float x0 = paused ? 0.0f : (fb_w - 320.0f) * 0.5f * sx;
        const float x1 = paused ? static_cast<float>(kScreenWidth) : x0 + 320.0f * sx;

        const float u_max = static_cast<float>(paused ? kScreenWidth : backdrop_w_) / 512.0f;
        const float v_max = static_cast<float>(paused ? kScreenHeight : backdrop_h_) / 256.0f;
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *ph = hdr;
        pvr_dr_commit(ph);
        const float xs[4] = {x0, x1, x0, x1};
        const float ys[4] = {0.0f, 0.0f, static_cast<float>(kScreenHeight), static_cast<float>(kScreenHeight)};
        const float us[4] = {0.0f, u_max, 0.0f, u_max};
        const float vs[4] = {0.0f, 0.0f, v_max, v_max};
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = xs[i];
            v->y = ys[i];
            v->z = foreground ? 999.0f : 0.5f;
            v->u = us[i];
            v->v = vs[i];
            v->argb = argb;
            v->oargb = 0u;
            pvr_dr_commit(v);
        }
        pvr_dr_finish();
    }

    static void wait_for_pvr_idle() {
        pvr_wait_ready();
        pvr_wait_render_done();
    }

    void ensure_render_idle() {
        if (!render_idle_) {
            if (track_idle_timing_) {
                const std::uint64_t t0 = timer_us_gettime64();
                pvr_wait_render_done();
                frame_idle_us_ += timer_us_gettime64() - t0;
            } else {
                pvr_wait_render_done();
            }
            render_idle_ = true;
        }
    }

    int submit_loading_card() {
        if (!loading_card_vram_ || loading_card_w_ <= 0 || loading_card_h_ <= 0)
            return 0;
        pvr_wait_ready();
        render_idle_ = false;

        const float fb_w = static_cast<float>(viewport_.framebuffer_width > 320 ? viewport_.framebuffer_width : 320);
        const float sx = static_cast<float>(kScreenWidth) / fb_w;
        const float x0 = static_cast<float>(loading_card_x_) * sx;
        const float x1 = static_cast<float>(loading_card_x_ + loading_card_w_) * sx;
        const float y0 = static_cast<float>(loading_card_y_);
        const float y1 = static_cast<float>(loading_card_y_ + loading_card_h_);
        const float u1 = static_cast<float>(loading_card_w_) / 256.0f;
        const float v1 = static_cast<float>(loading_card_h_) / 32.0f;

        pvr_poly_cxt_t cxt;
        pvr_poly_hdr_t hdr;
        pvr_poly_cxt_txr(&cxt, PVR_LIST_PT_POLY, PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED, 256, 32,
                         loading_card_vram_, PVR_FILTER_NONE);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.txr.env = PVR_TXRENV_REPLACE;
        cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&hdr, &cxt);

        pvr_scene_begin();
        pvr_list_begin(PVR_LIST_OP_POLY);
        submit_black_background_quad();
        pvr_list_finish();

        pvr_list_begin(PVR_LIST_PT_POLY);
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *ph = hdr;
        pvr_dr_commit(ph);
        const float xs[4] = {x0, x1, x0, x1};
        const float ys[4] = {y0, y0, y1, y1};
        const float us[4] = {0.0f, u1, 0.0f, u1};
        const float vs[4] = {0.0f, 0.0f, v1, v1};
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = xs[i];
            v->y = ys[i];
            v->z = 1.0f;
            v->u = us[i];
            v->v = vs[i];
            v->argb = 0xFFFFFFFFu;
            v->oargb = 0u;
            pvr_dr_commit(v);
        }
        pvr_dr_finish();
        pvr_list_finish();
        pvr_scene_finish();
        return 1;
    }

    void submit_black_background_quad() {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *ph = hdr_op_untex_;
        pvr_dr_commit(ph);
        const float xs[4] = {0.0f, static_cast<float>(kScreenWidth), 0.0f, static_cast<float>(kScreenWidth)};
        const float ys[4] = {0.0f, 0.0f, static_cast<float>(kScreenHeight), static_cast<float>(kScreenHeight)};
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = xs[i];
            v->y = ys[i];
            v->z = 0.25f;
            v->u = 0.0f;
            v->v = 0.0f;
            v->argb = 0xFF000000u;
            v->oargb = 0u;
            pvr_dr_commit(v);
        }
        pvr_dr_finish();
    }

    void ensure_pause_banner_uploaded() {
        if (pause_banner_vram_)
            return;
        pause_banner_vram_ = pvr_mem_malloc(256u * 32u * sizeof(std::uint16_t));
        if (!pause_banner_vram_)
            return;
        ensure_render_idle();
        constexpr int kPauseW = 138;
        constexpr int kPauseH = 27;
        const short key = gMenuPauseControlKeys[0];
        const auto to_pause_argb1555 = [key](short raw) -> std::uint16_t {
            if (raw == key)
                return 0u;
            const auto v = static_cast<std::uint16_t>(raw);
            // gMenuPauseControlKeys is stored in PS1 BGR555 (0BBBBBGGGGGRRRRR), matching gFramebufferPtr.
            return static_cast<std::uint16_t>(0x8000u | ((v & 0x001Fu) << 10) | (v & 0x03E0u) | ((v >> 10) & 0x001Fu));
        };
        auto *dst_base = reinterpret_cast<volatile std::uint32_t *>(pause_banner_vram_);
        for (int y = 0; y < 32; ++y) {
            volatile std::uint32_t *dst = dst_base + static_cast<std::size_t>(y) * 128u;
            if (y < kPauseH) {
                const short *src = gMenuPauseControlKeys + static_cast<std::size_t>(y) * kPauseW;
                for (int x = 0; x < 256; x += 2) {
                    const std::uint16_t p0 = (x < kPauseW) ? to_pause_argb1555(src[x]) : 0u;
                    const std::uint16_t p1 = (x + 1 < kPauseW) ? to_pause_argb1555(src[x + 1]) : 0u;
                    dst[x >> 1] = static_cast<std::uint32_t>(p0) | (static_cast<std::uint32_t>(p1) << 16);
                }
            } else {
                for (int x = 0; x < 128; ++x)
                    dst[x] = 0u;
            }
        }
    }

    void submit_pause_overlay() {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        // 50% translucent black dim quad over the frozen gameplay frame.
        {
            auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
            *ph = hdr_tr_untex_;
            pvr_dr_commit(ph);
            const float xs[4] = {0.0f, static_cast<float>(kScreenWidth), 0.0f, static_cast<float>(kScreenWidth)};
            const float ys[4] = {0.0f, 0.0f, static_cast<float>(kScreenHeight), static_cast<float>(kScreenHeight)};
            for (int i = 0; i < 4; ++i) {
                auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
                v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                v->x = xs[i];
                v->y = ys[i];
                v->z = 900.0f;
                v->u = 0.0f;
                v->v = 0.0f;
                v->argb = 0x80000000u;
                v->oargb = 0u;
                pvr_dr_commit(v);
            }
        }
        // Vanilla "PAUSED" bitmap (gMenuPauseControlKeys: 138x27) centered at (91, 106).
        if (pause_banner_vram_) {
            pvr_poly_cxt_t cxt;
            pvr_poly_hdr_t hdr;
            pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED, 256, 32,
                             pause_banner_vram_, PVR_FILTER_NONE);
            cxt.gen.culling = PVR_CULLING_NONE;
            cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
            cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
            cxt.txr.env = PVR_TXRENV_REPLACE;
            cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
            pvr_poly_compile(&hdr, &cxt);

            auto *ph = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
            *ph = hdr;
            pvr_dr_commit(ph);

            constexpr float x0 = 91.0f;
            constexpr float y0 = 106.0f;
            constexpr float x1 = x0 + 138.0f;
            constexpr float y1 = y0 + 27.0f;
            constexpr float u1 = 138.0f / 256.0f;
            constexpr float v1 = 27.0f / 32.0f;
            const float xs[4] = {x0, x1, x0, x1};
            const float ys[4] = {y0, y0, y1, y1};
            const float us[4] = {0.0f, u1, 0.0f, u1};
            const float vs[4] = {0.0f, 0.0f, v1, v1};
            for (int i = 0; i < 4; ++i) {
                auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
                v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                v->x = xs[i];
                v->y = ys[i];
                v->z = 950.0f;
                v->u = us[i];
                v->v = vs[i];
                v->argb = 0xFFFFFFFFu;
                v->oargb = 0u;
                pvr_dr_commit(v);
            }
        }
        pvr_dr_finish();
    }

    int submit_scene(const std::vector<DrawCmd> &op, const std::vector<DrawCmd> &pt,
                     const std::vector<DrawCmd> &tr, bool draw_backdrop, bool full_step, bool skip_prepare) {
        const bool sample_timing = (frame_count_ == 0 || frame_count_ == 9 || ((frame_count_ + 1) % 60) == 0);
        const std::uint64_t t0 = timer_us_gettime64();
        frame_uploads_ = 0;
        track_idle_timing_ = true;
        frame_idle_us_ = 0;

        // 1. Wait for TA readiness to submit the next frame; defer pvr_wait_render_done() lazily
        // until we actually mutate texture pages, palette RAM, or overflow atlases.
        pvr_wait_ready();
        render_idle_ = false;
        const std::uint64_t t_wait = timer_us_gettime64();

        // 2. Assign hardware palette banks and ensure dirty VRAM pages are uploaded.
        if (!skip_prepare)
            prepare_palettes_and_textures(pt, tr);
        const bool draw_pause_overlay = viewport_.freeze_frame && gMusicPlaybackPaused != 0;
        if (draw_pause_overlay)
            ensure_pause_banner_uploaded();
        const std::uint64_t t_prep = timer_us_gettime64();

        const float fb_w = static_cast<float>(viewport_.framebuffer_width > 320 ? viewport_.framebuffer_width : 320);
        const float sx = static_cast<float>(kScreenWidth) / fb_w;
        // 320x240 native 240p: Gex draws inside y = [8..232), centered 1:1 with 8px top/bottom overscan.
        const float sy = 1.0f;
        const float y_off = 0.0f;

        // 3. Submit to PowerVR2 via zero-copy Store Queue Direct Rendering (JM-1, JM-6, JM-7).
        pvr_scene_begin();

        const bool has_backdrop = draw_backdrop && rgb565_overlay_vram_ != nullptr;
        pvr_list_begin(PVR_LIST_OP_POLY);
        // Always lay down an opaque black base quad at z=0.25 so punch-through screens (e.g. TV static)
        // never expose the hardware background plane when op_cmds_ is empty.
        submit_black_background_quad();
        if (has_backdrop || pause_backdrop_vram_)
            submit_backdrop();
        if (!op.empty())
            submit_untextured_list(op, hdr_op_untex_, sx, sy, y_off, full_step);
        // Letterbox/pillarbox clip bars when viewport is narrowed (e.g. level map / menus).
        if (viewport_.clip_left > 0)
            submit_clip_bar(0.0f, static_cast<float>(viewport_.clip_left) * sx, 999.0f);
        if (viewport_.clip_right < static_cast<int>(fb_w))
            submit_clip_bar(static_cast<float>(viewport_.clip_right) * sx, static_cast<float>(kScreenWidth), 999.0f);
        pvr_list_finish();

        bool has_pt_overbright = false;
        if (!pt.empty()) {
            pvr_list_begin(PVR_LIST_PT_POLY);
            has_pt_overbright = submit_textured_list(pt, hdr_pt_tex_, false, sx, sy, y_off, full_step);
            pvr_list_finish();
        }

        const bool crossfade = pause_backdrop_vram_ && pause_overlay_alpha_;
        if (!tr.empty() || has_pt_overbright || has_pt_bilinear_tr_ || draw_pause_overlay || crossfade || hud_font_vram_) {
            pvr_list_begin(PVR_LIST_TR_POLY);
            if (has_pt_overbright)
                submit_overbright_pt_list(pt, sx, sy, y_off, full_step);
            if (has_pt_bilinear_tr_)
                submit_bilinear_pt_list(pt, sx, sy, y_off, full_step);
            if (!tr.empty())
                submit_translucent_list(tr, sx, sy, y_off, full_step);
            if (draw_pause_overlay)
                submit_pause_overlay();
            if (crossfade)
                submit_backdrop(true);
            if (hud_font_vram_)
                submit_perf_hud();
            pvr_list_finish();
        }

        pvr_scene_finish();

        update_perf_hud();
        accum_uploads_ += frame_uploads_;
        const std::uint64_t t1 = timer_us_gettime64();
        const std::uint64_t prep_total = t_prep - t_wait;
        const std::uint64_t prep_work = (prep_total >= frame_idle_us_) ? (prep_total - frame_idle_us_) : 0u;
        accum_wait_us_ += (t_wait - t0);
        accum_idle_us_ += frame_idle_us_;
        accum_prep_us_ += prep_work;
        accum_dr_us_ += (t1 - t_prep);
        ++frame_count_;
        if (sample_timing) {
            const std::uint32_t vb = vblank_count();
            const std::uint32_t dvb = vb - last_log_vb_;
            last_log_vb_ = vb;
            const std::uint64_t wall_dt = (last_log_us_ != 0) ? (t1 - last_log_us_) : 0;
            last_log_us_ = t1;
            const std::uint32_t wall_ms = static_cast<std::uint32_t>(wall_dt / 1000u);
            const std::uint32_t nframes = (frame_count_ == 1) ? 1u : (frame_count_ == 10 ? 9u : 60u);
            const std::uint32_t fps_x10 = (wall_ms > 0) ? (nframes * 10000u / wall_ms) : 0u;
            const std::uint32_t w_ms = static_cast<std::uint32_t>(accum_wait_us_ / 1000u);
            const std::uint32_t i_ms = static_cast<std::uint32_t>(accum_idle_us_ / 1000u);
            const std::uint32_t p_ms = static_cast<std::uint32_t>(accum_prep_us_ / 1000u);
            const std::uint32_t d_ms = static_cast<std::uint32_t>(accum_dr_us_ / 1000u);
            const std::uint32_t known = w_ms + i_ms + p_ms + d_ms;
            const std::uint32_t g_ms = (wall_ms > known) ? (wall_ms - known) : 0u;
            dbgio_printf("[GEX DC] f=%u fps=%u.%u wall=%ums dvb=%u [w=%u i=%u p=%u d=%u g=%u] up=%u (op=%u pt=%u tr=%u p4=%d/%d p8=%d/%d atl=%u rst=%u vram=%uKB oom=%u skip=%u)\n",
                         static_cast<unsigned>(frame_count_), static_cast<unsigned>(fps_x10 / 10u),
                         static_cast<unsigned>(fps_x10 % 10u), static_cast<unsigned>(wall_ms),
                         static_cast<unsigned>(dvb), static_cast<unsigned>(w_ms), static_cast<unsigned>(i_ms),
                         static_cast<unsigned>(p_ms), static_cast<unsigned>(d_ms), static_cast<unsigned>(g_ms),
                         static_cast<unsigned>(accum_uploads_), static_cast<unsigned>(op.size()),
                         static_cast<unsigned>(pt.size()), static_cast<unsigned>(tr.size()),
                         frame_pal4_count_, frame_pal4_overflow_, frame_pal8_count_, frame_pal8_overflow_,
                         static_cast<unsigned>(accum_atlas_bakes_), static_cast<unsigned>(accum_atlas_resets_),
                         static_cast<unsigned>(pvr_mem_available() / 1024u),
                         static_cast<unsigned>(accum_oom_), static_cast<unsigned>(accum_skip_));
            accum_uploads_ = 0;
            accum_atlas_bakes_ = 0;
            accum_atlas_resets_ = 0;
            accum_oom_ = 0;
            accum_skip_ = 0;
            accum_wait_us_ = 0;
            accum_idle_us_ = 0;
            accum_prep_us_ = 0;
            accum_dr_us_ = 0;
        }
        return 1;
    }
    struct PalCacheEntry {
        std::uint32_t key{0}; // clut | (semi ? 0x10000 : 0)
        std::uint32_t gen{0};
        bool valid{false};
    };

    struct Pal4CacheEntry {
        std::uint32_t content_hash{0};
        std::uint8_t semi{0};
        bool valid{false};
        std::uint16_t words[16]{};
    };

    struct Pal4Cand {
        std::uint32_t content_hash{0};
        std::uint32_t area{0};
        std::uint16_t clut{0};
        std::uint8_t semi{0};
        std::uint16_t words[16]{};
    };

    struct Pal8Cand {
        std::uint32_t key{0};
        std::uint32_t area{0};
        std::uint16_t clut{0};
        std::uint8_t semi{0};
    };

    struct AtlasEntry {
        std::uint16_t tpage{0};
        std::uint16_t clut{0};
        std::uint8_t u0{0};
        std::uint8_t v0{0};
        std::uint16_t w{0};
        std::uint16_t h{0};
        std::uint8_t semi{0};
        std::uint8_t used{0};
        std::uint32_t page_gen{0};
        std::uint32_t clut_gen{0};
        std::uint16_t ax{0};
        std::uint16_t ay{0};
    };

    struct AtlasRemap {
        std::uint16_t ax{0};
        std::uint16_t ay{0};
        std::uint8_t u0{0};
        std::uint8_t v0{0};
        std::uint8_t buf{0};
        std::int8_t bank{-1};
        bool active{false};
        bool is_tr{false};
        bool bilinear_tr{false};
    };

    struct PalLutEntry {
        std::uint32_t key{0};
        std::uint16_t gen{0};
        std::int16_t idx{-1};
    };

    struct AtlasShelf {
        std::uint16_t y{0};
        std::uint16_t x{0};
        bool active{false};
    };

    struct AtlasState {
        pvr_ptr_t vram[2]{nullptr, nullptr};
        pvr_poly_hdr_t hdr[2]{};
        pvr_poly_hdr_t overbright_hdr[2]{};
        pvr_poly_hdr_t hdr_bilinear[2]{};
        pvr_poly_hdr_t overbright_hdr_bilinear[2]{};
        int active_buf{0};
        int cursor_y{0};
        std::array<AtlasShelf, kNumAtlasShelves> shelves{};
        std::size_t used{0};
        std::array<AtlasEntry, kAtlasTableSize> table{};
    };

    void reset_atlas_cache(AtlasState &atlas) {
        atlas.cursor_y = 0;
        for (auto &s : atlas.shelves) {
            s.y = 0;
            s.x = 0;
            s.active = false;
        }
        atlas.used = 0;
        for (auto &e : atlas.table)
            e.used = 0;
    }

    void swap_and_reset_atlas(AtlasState &atlas) {
        atlas.active_buf ^= 1;
        reset_atlas_cache(atlas);
        ++accum_atlas_resets_;
    }

    static int atlas_shelf_bucket(int h) {
        for (int i = 0; i < kNumAtlasShelves; ++i) {
            if (h <= kAtlasShelfHeights[i])
                return i;
        }
        return -1;
    }

    bool ensure_atlas_vram(AtlasState &atlas, bool is_tr) {
        if (atlas.vram[0] && atlas.vram[1])
            return true;
        const int w = is_tr ? kAtlasTrW : kAtlasPtW;
        const int h = is_tr ? kAtlasTrH : kAtlasPtH;
        const std::uint32_t fmt =
            (is_tr ? PVR_TXRFMT_ARGB4444 : PVR_TXRFMT_ARGB1555) | PVR_TXRFMT_NONTWIDDLED;
        for (int i = 0; i < 2; ++i) {
            if (!atlas.vram[i]) {
                atlas.vram[i] = pvr_mem_malloc(static_cast<std::size_t>(w) * h * sizeof(std::uint16_t));
                if (!atlas.vram[i]) {
                    ++accum_oom_;
                    return false;
                }
            }
            pvr_poly_cxt_t cxt;
            pvr_poly_cxt_txr(&cxt, is_tr ? PVR_LIST_TR_POLY : PVR_LIST_PT_POLY, fmt, w, h, atlas.vram[i],
                             PVR_FILTER_NONE);
            cxt.gen.culling = PVR_CULLING_NONE;
            cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
            if (is_tr) {
                cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
                cxt.blend.src = PVR_BLEND_SRCALPHA;
                cxt.blend.dst = PVR_BLEND_INVSRCALPHA;
            }
            cxt.gen.shading = PVR_SHADE_FLAT;
            cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
            cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
            pvr_poly_compile(&atlas.hdr[i], &cxt);

            pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, fmt, w, h, atlas.vram[i], PVR_FILTER_NONE);
            cxt.gen.culling = PVR_CULLING_NONE;
            cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
            cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
            cxt.blend.src = PVR_BLEND_SRCALPHA;
            cxt.blend.dst = PVR_BLEND_ONE;
            cxt.gen.shading = PVR_SHADE_FLAT;
            cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
            cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
            pvr_poly_compile(&atlas.overbright_hdr[i], &cxt);

            if (is_tr) {
                pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, fmt, w, h, atlas.vram[i], PVR_FILTER_BILINEAR);
                cxt.gen.culling = PVR_CULLING_NONE;
                cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
                cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
                cxt.blend.src = PVR_BLEND_SRCALPHA;
                cxt.blend.dst = PVR_BLEND_INVSRCALPHA;
                cxt.gen.shading = PVR_SHADE_FLAT;
                cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
                cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
                pvr_poly_compile(&atlas.hdr_bilinear[i], &cxt);

                pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, fmt, w, h, atlas.vram[i], PVR_FILTER_BILINEAR);
                cxt.gen.culling = PVR_CULLING_NONE;
                cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
                cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
                cxt.blend.src = PVR_BLEND_SRCALPHA;
                cxt.blend.dst = PVR_BLEND_ONE;
                cxt.gen.shading = PVR_SHADE_FLAT;
                cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
                cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
                pvr_poly_compile(&atlas.overbright_hdr_bilinear[i], &cxt);
            }
        }
        atlas.active_buf = 0;
        reset_atlas_cache(atlas);
        return true;
    }

    bool bake_to_atlas(const DrawCmd &cmd, bool is_tr, AtlasRemap &out, bool pad_opaque_bilinear = false) {
        out.active = false;
        out.is_tr = is_tr;
        out.bilinear_tr = false;
        const int mode = (cmd.tpage >> 7) & 3;
        if (mode != 0 && mode != 1)
            return false;
        AtlasState &atlas = is_tr ? atlas_tr_ : atlas_pt_;
        if (!ensure_atlas_vram(atlas, is_tr))
            return false;
        const int atlas_w = is_tr ? kAtlasTrW : kAtlasPtW;
        const int atlas_h = is_tr ? kAtlasTrH : kAtlasPtH;

        std::uint16_t u_min = cmd.u[0], u_max = cmd.u[0];
        std::uint16_t v_min = cmd.v[0], v_max = cmd.v[0];
        for (int i = 1; i < 4; ++i) {
            if (cmd.u[i] < u_min) u_min = cmd.u[i];
            if (cmd.u[i] > u_max) u_max = cmd.u[i];
            if (cmd.v[i] < v_min) v_min = cmd.v[i];
            if (cmd.v[i] > v_max) v_max = cmd.v[i];
        }
        if (u_min >= 256 || v_min >= 256)
            return false;
        // All direct quads use exact exclusive UV bounds [u_min, u_max) x [v_min, v_max).
        const int w = std::max(1, std::min(256 - static_cast<int>(u_min), static_cast<int>(u_max - u_min)));
        const int h = std::max(1, std::min(256 - static_cast<int>(v_min), static_cast<int>(v_max - v_min)));

        const int px = cmd.tpage & 0xF;
        const int py = (cmd.tpage >> 4) & 1;
        const std::uint32_t pgen = region_generation(mode, px, py, u_min, v_min, w, h);
        const std::uint32_t cgen = clut_generation(mode, cmd.clut);
        const std::uint8_t semi = pad_opaque_bilinear ? 2u : (is_tr ? 1u : 0u);

        std::uint32_t hash = static_cast<std::uint32_t>(cmd.tpage) * 2654435761u ^
                             (static_cast<std::uint32_t>(cmd.clut) * 2246822519u) ^
                             (static_cast<std::uint32_t>(u_min) << 16) ^ (static_cast<std::uint32_t>(v_min) << 8) ^
                             (static_cast<std::uint32_t>(w) << 4) ^ static_cast<std::uint32_t>(h) ^
                             (static_cast<std::uint32_t>(semi) << 24);
        std::size_t slot = hash & (kAtlasTableSize - 1);
        for (std::size_t probe = 0; probe < kAtlasTableSize; ++probe) {
            AtlasEntry &e = atlas.table[slot];
            if (!e.used)
                break;
            if (e.tpage == cmd.tpage && e.clut == cmd.clut && e.u0 == u_min && e.v0 == v_min && e.w == w && e.h == h &&
                e.semi == semi && e.page_gen == pgen && e.clut_gen == cgen) {
                out.ax = e.ax;
                out.ay = e.ay;
                out.u0 = static_cast<std::uint8_t>(u_min);
                out.v0 = static_cast<std::uint8_t>(v_min);
                out.buf = static_cast<std::uint8_t>(atlas.active_buf);
                out.active = true;
                out.bilinear_tr = pad_opaque_bilinear;
                return true;
            }
            slot = (slot + 1) & (kAtlasTableSize - 1);
        }

        // Align allocation width to 16 pixels (32 bytes) so every row destination and length is
        // 32-byte aligned for SH-4 Store Queue (sq_cpy) transfers without uncached bus stalls.
        const int pad_px = pad_opaque_bilinear ? 1 : 0;
        const int w_padded = w + pad_px * 2;
        const int h_padded = h + pad_px * 2;
        const int w_alloc = (w_padded + 15) & ~15;
        const int bucket = (!is_tr || h_padded <= 64) ? atlas_shelf_bucket(h_padded) : -1;
        int ax = 0;
        int ay = 0;
        if (atlas.used >= kAtlasTableSize - 32) {
            ensure_render_idle();
            swap_and_reset_atlas(atlas);
            slot = hash & (kAtlasTableSize - 1);
        }
        if (bucket >= 0) {
            AtlasShelf &sh = atlas.shelves[bucket];
            const int shelf_h = kAtlasShelfHeights[bucket];
            if (!sh.active || static_cast<int>(sh.x) + w_alloc > atlas_w) {
                if (atlas.cursor_y + shelf_h > atlas_h) {
                    ensure_render_idle();
                    swap_and_reset_atlas(atlas);
                    slot = hash & (kAtlasTableSize - 1);
                }
                sh.y = static_cast<std::uint16_t>(atlas.cursor_y);
                sh.x = 0;
                sh.active = true;
                atlas.cursor_y += shelf_h;
            }
            ax = static_cast<int>(sh.x);
            ay = static_cast<int>(sh.y);
            sh.x = static_cast<std::uint16_t>(sh.x + w_alloc);
        } else {
            if (atlas.cursor_y + h_padded > atlas_h) {
                ensure_render_idle();
                swap_and_reset_atlas(atlas);
                slot = hash & (kAtlasTableSize - 1);
            }
            ax = 0;
            ay = atlas.cursor_y;
            atlas.cursor_y += h_padded;
        }
        // Appending into unused regions of the double-buffered atlas never overlaps pixels sampled by
        // the previous frame's ISP pass, so no ensure_render_idle() stall is needed here.

        const std::uint8_t *vram_bytes = reinterpret_cast<const std::uint8_t *>(gex::vram.data());
        const std::size_t base_row_byte =
            static_cast<std::size_t>(py * 256) * 2048u + static_cast<std::size_t>(px) * 128u;
        std::uint8_t *atlas_bytes = reinterpret_cast<std::uint8_t *>(atlas.vram[atlas.active_buf]);
        const std::size_t row_copy_bytes = static_cast<std::size_t>(w_alloc) * sizeof(std::uint16_t);
        const bool pal_semi = is_tr && !pad_opaque_bilinear;

        if (pad_opaque_bilinear) {
            std::memset(g_atlas_row_stage, 0, row_copy_bytes);
            sq_cpy(atlas_bytes + (static_cast<std::size_t>(ay) * atlas_w + ax) * sizeof(std::uint16_t),
                   g_atlas_row_stage, row_copy_bytes);
        }

        if (mode == 0) {
            std::uint16_t pal[16];
            const std::uint32_t offset = static_cast<std::uint32_t>(cmd.clut) << 4;
            const std::uint16_t *clut_src = gex::vram.data() + (offset & 0x7FFF0u);
            for (int c = 0; c < 16; ++c)
                pal[c] = is_tr ? ps1_to_argb4444(clut_src[c], pal_semi) : ps1_to_argb1555(clut_src[c]);

            for (int row = 0; row < h; ++row) {
                const std::uint8_t *vrow = vram_bytes + base_row_byte + static_cast<std::size_t>(v_min + row) * 2048u;
                if (pad_opaque_bilinear)
                    g_atlas_row_stage[0] = 0;
                for (int col = 0; col < w; ++col) {
                    const int sx = static_cast<int>(u_min) + col;
                    const std::uint8_t b = vrow[sx >> 1];
                    g_atlas_row_stage[pad_px + col] = pal[(sx & 1) ? (b >> 4) : (b & 0x0Fu)];
                }
                const std::uint16_t pad = pad_opaque_bilinear ? 0u : g_atlas_row_stage[pad_px + w - 1];
                for (int col = pad_px + w; col < w_alloc; ++col)
                    g_atlas_row_stage[col] = pad;
                sq_cpy(atlas_bytes + (static_cast<std::size_t>(ay + pad_px + row) * atlas_w + ax) * sizeof(std::uint16_t),
                       g_atlas_row_stage, row_copy_bytes);
            }
        } else {
            std::uint16_t pal[256];
            const std::uint16_t *clut_src = gex::vram.data() + clut_offset_8bpp(cmd.clut);
            for (int c = 0; c < 256; ++c)
                pal[c] = is_tr ? ps1_to_argb4444(clut_src[c], pal_semi) : ps1_to_argb1555(clut_src[c]);
            const int max_cols = std::min(256, (16 - px) * 128);
            for (int row = 0; row < h; ++row) {
                const std::uint8_t *vrow = vram_bytes + base_row_byte + static_cast<std::size_t>(v_min + row) * 2048u;
                if (pad_opaque_bilinear)
                    g_atlas_row_stage[0] = 0;
                for (int col = 0; col < w; ++col) {
                    const int sx = static_cast<int>(u_min) + col;
                    g_atlas_row_stage[pad_px + col] = (sx < max_cols) ? pal[vrow[sx]] : 0;
                }
                const std::uint16_t pad = pad_opaque_bilinear ? 0u : g_atlas_row_stage[pad_px + w - 1];
                for (int col = pad_px + w; col < w_alloc; ++col)
                    g_atlas_row_stage[col] = pad;
                sq_cpy(atlas_bytes + (static_cast<std::size_t>(ay + pad_px + row) * atlas_w + ax) * sizeof(std::uint16_t),
                       g_atlas_row_stage, row_copy_bytes);
            }
        }

        if (pad_opaque_bilinear) {
            std::memset(g_atlas_row_stage, 0, row_copy_bytes);
            sq_cpy(atlas_bytes + (static_cast<std::size_t>(ay + pad_px + h) * atlas_w + ax) * sizeof(std::uint16_t),
                   g_atlas_row_stage, row_copy_bytes);
        }

        // Insert into open-addressed hash table.
        while (atlas.table[slot].used)
            slot = (slot + 1) & (kAtlasTableSize - 1);
        AtlasEntry &e = atlas.table[slot];
        e.tpage = cmd.tpage;
        e.clut = cmd.clut;
        e.u0 = static_cast<std::uint8_t>(u_min);
        e.v0 = static_cast<std::uint8_t>(v_min);
        e.w = static_cast<std::uint16_t>(w);
        e.h = static_cast<std::uint16_t>(h);
        e.semi = semi;
        e.used = 1;
        e.page_gen = pgen;
        e.clut_gen = cgen;
        e.ax = static_cast<std::uint16_t>(ax + pad_px);
        e.ay = static_cast<std::uint16_t>(ay + pad_px);
        ++atlas.used;
        ++accum_atlas_bakes_;

        out.ax = e.ax;
        out.ay = e.ay;
        out.u0 = e.u0;
        out.v0 = e.v0;
        out.buf = static_cast<std::uint8_t>(atlas.active_buf);
        out.active = true;
        out.bilinear_tr = pad_opaque_bilinear;
        return true;
    }

    void init_header_templates() {
        pvr_poly_cxt_t cxt;

        pvr_poly_cxt_col(&cxt, PVR_LIST_OP_POLY);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.gen.shading = PVR_SHADE_GOURAUD;
        pvr_poly_compile(&hdr_op_untex_, &cxt);

        pvr_poly_cxt_txr(&cxt, PVR_LIST_PT_POLY, PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_TWIDDLED, 256, 256, nullptr,
                         PVR_FILTER_NONE);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.gen.shading = PVR_SHADE_FLAT;
        cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
        cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
        // Keep default SRCALPHA/INVSRCALPHA on PT (JM-3).
        pvr_poly_compile(&hdr_pt_tex_, &cxt);

        pvr_poly_cxt_col(&cxt, PVR_LIST_TR_POLY);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
        cxt.gen.shading = PVR_SHADE_GOURAUD;
        pvr_poly_compile(&hdr_tr_untex_, &cxt);

        pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_TWIDDLED, 256, 256, nullptr,
                         PVR_FILTER_NONE);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
        cxt.gen.shading = PVR_SHADE_FLAT;
        cxt.txr.env = PVR_TXRENV_MODULATEALPHA;
        cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&hdr_tr_tex_, &cxt);

        cxt.blend.src = PVR_BLEND_SRCALPHA;
        cxt.blend.dst = PVR_BLEND_ONE;
        pvr_poly_compile(&hdr_tr_overbright_, &cxt);
    }

    std::uint32_t region_generation(int mode, int page_x, int page_y, int u_min, int v_min, int w, int h) const {
        const int shift = (mode == 0) ? 2 : (mode == 1 ? 1 : 0);
        const int wx0 = std::min(1023, page_x * 64 + (u_min >> shift));
        const int wx1 = std::min(1023, page_x * 64 + ((u_min + w - 1) >> shift));
        const int wy0 = std::min(511, page_y * 256 + v_min);
        const int wy1 = std::min(511, page_y * 256 + (v_min + h - 1));
        const int cx0 = wx0 >> 4;
        const int cx1 = wx1 >> 4;
        const int cy0 = wy0 >> 4;
        const int cy1 = wy1 >> 4;
        std::uint32_t hash = 2166136261u;
        for (int cy = cy0; cy <= cy1; ++cy) {
            const std::size_t row_base = static_cast<std::size_t>(cy) * 64u;
            for (int cx = cx0; cx <= cx1; ++cx)
                hash = (hash ^ vram_cell_gen_[row_base + static_cast<std::size_t>(cx)]) * 16777619u;
        }
        return hash ? hash : 1u;
    }

    pvr_ptr_t evict_lru_page_and_alloc(std::size_t bytes) {
        // First reclaim idle secondary ping-pong buffers before evicting any active page.
        for (auto &mode_slots : pages_) {
            for (auto &s : mode_slots) {
                const int other = s.active_buf ^ 1;
                if (!s.vram_addr[other])
                    continue;
                if (s.buf_last_frame[other] == frame_count_ + 1u)
                    continue;
                if (!render_idle_ && frame_count_ > 0 && s.buf_last_frame[other] == frame_count_)
                    ensure_render_idle();
                pvr_mem_free(s.vram_addr[other]);
                s.vram_addr[other] = nullptr;
                s.dirty_mask[other][0] = s.dirty_mask[other][1] = s.dirty_mask[other][2] = s.dirty_mask[other][3] = 0;
                s.buf_last_frame[other] = 0;
                pvr_ptr_t mem = pvr_mem_malloc(bytes);
                if (mem)
                    return mem;
            }
        }
        for (;;) {
            TexturePageSlot *victim = nullptr;
            for (auto &mode_slots : pages_) {
                for (auto &s : mode_slots) {
                    if ((!s.vram_addr[0] && !s.vram_addr[1]) || s.last_used_frame == frame_count_)
                        continue;
                    if (!victim || s.last_used_frame < victim->last_used_frame)
                        victim = &s;
                }
            }
            if (!victim)
                return nullptr;
            ensure_render_idle();
            for (int b = 0; b < 2; ++b) {
                if (victim->vram_addr[b]) {
                    pvr_mem_free(victim->vram_addr[b]);
                    victim->vram_addr[b] = nullptr;
                }
                victim->dirty_mask[b][0] = victim->dirty_mask[b][1] = victim->dirty_mask[b][2] =
                    victim->dirty_mask[b][3] = 0;
                victim->buf_last_frame[b] = 0;
            }
            victim->active_buf = 0;
            pvr_ptr_t mem = pvr_mem_malloc(bytes);
            if (mem)
                return mem;
        }
    }

    pvr_ptr_t ensure_texture_page(int mode, int page_x, int page_y) {
        const int slot_idx = page_y * 16 + page_x;
        TexturePageSlot &slot = pages_[mode][slot_idx];
        const std::uint32_t cur_stamp = frame_count_ + 1u;
        slot.last_used_frame = frame_count_;

        auto is_buf_busy = [&](int b) {
            return !render_idle_ && frame_count_ > 0 && slot.buf_last_frame[b] == frame_count_;
        };

        int buf = slot.active_buf;
        if (!slot.vram_addr[buf]) {
            const std::size_t bytes = (mode == 0) ? 32768u : (mode == 1 ? 65536u : 131072u);
            slot.vram_addr[buf] = pvr_mem_malloc(bytes);
            if (!slot.vram_addr[buf])
                slot.vram_addr[buf] = evict_lru_page_and_alloc(bytes);
            if (!slot.vram_addr[buf]) {
                ++accum_oom_;
                return nullptr;
            }
            slot.mode = static_cast<std::uint8_t>(mode);
            slot.dirty_mask[buf][0] = slot.dirty_mask[buf][1] = slot.dirty_mask[buf][2] = slot.dirty_mask[buf][3] = 0;
            slot.buf_last_frame[buf] = cur_stamp;
            // Brand-new VRAM allocation is never referenced by the previous frame's ISP pass.
            ++frame_uploads_;
            if (mode == 0)
                twiddle_page_4bpp(page_x, page_y, slot.vram_addr[buf]);
            else if (mode == 1)
                twiddle_page_8bpp(page_x, page_y, slot.vram_addr[buf]);
            else
                twiddle_page_15bpp(page_x, page_y, slot.vram_addr[buf]);
            return slot.vram_addr[buf];
        }

        const std::uint64_t any_dirty = slot.dirty_mask[buf][0] | slot.dirty_mask[buf][1] | slot.dirty_mask[buf][2] |
                                        slot.dirty_mask[buf][3];
        if (!any_dirty) {
            slot.buf_last_frame[buf] = cur_stamp;
            return slot.vram_addr[buf];
        }

        // If the active buffer is currently being read by the previous frame's ISP pass,
        // ping-pong to the other buffer so we never stall on pvr_wait_render_done().
        bool need_sync = false;
        if (is_buf_busy(buf)) {
            const int other = buf ^ 1;
            if (!slot.vram_addr[other]) {
                const std::size_t bytes = (mode == 0) ? 32768u : (mode == 1 ? 65536u : 131072u);
                pvr_ptr_t mem = pvr_mem_malloc(bytes);
                if (mem) {
                    slot.vram_addr[other] = mem;
                    slot.active_buf = static_cast<std::uint8_t>(other);
                    slot.dirty_mask[other][0] = slot.dirty_mask[other][1] = slot.dirty_mask[other][2] =
                        slot.dirty_mask[other][3] = 0;
                    slot.buf_last_frame[other] = cur_stamp;
                    ++frame_uploads_;
                    if (mode == 0)
                        twiddle_page_4bpp(page_x, page_y, mem);
                    else if (mode == 1)
                        twiddle_page_8bpp(page_x, page_y, mem);
                    else
                        twiddle_page_15bpp(page_x, page_y, mem);
                    return mem;
                }
                need_sync = true;
            } else if (!is_buf_busy(other)) {
                buf = other;
                slot.active_buf = static_cast<std::uint8_t>(other);
            } else {
                need_sync = true;
            }
        }

        const std::uint64_t *dmask = slot.dirty_mask[buf];
        const int dirty_count = __builtin_popcountll(dmask[0]) + __builtin_popcountll(dmask[1]) +
                                __builtin_popcountll(dmask[2]) + __builtin_popcountll(dmask[3]);
        const int max_partial = (mode == 2) ? 64 : 96;
        ++frame_uploads_;

        if (dirty_count >= max_partial) {
            if (mode == 0) {
                const std::uint8_t *vram_bytes = reinterpret_cast<const std::uint8_t *>(gex::vram.data());
                const std::size_t base_row_byte =
                    static_cast<std::size_t>(page_y * 256) * 2048u + static_cast<std::size_t>(page_x) * 128u;
                for (int y = 0; y < 256; y += 2) {
                    const std::uint8_t *row0 = vram_bytes + base_row_byte + static_cast<std::size_t>(y) * 2048u;
                    const std::uint8_t *row1 = row0 + 2048u;
                    const std::uint16_t ty_pair = g_twiddle_y_half[y];
                    for (int x = 0; x < 256; x += 2) {
                        const std::uint8_t p0 = row0[x >> 1];
                        const std::uint8_t p1 = row1[x >> 1];
                        const std::uint16_t idx0 = static_cast<std::uint16_t>(ty_pair | g_twiddle_x_half[x]);
                        const std::uint16_t idx1 = static_cast<std::uint16_t>(ty_pair | g_twiddle_x_half[x + 1]);
                        g_twiddle_stage_4bpp[idx0] = static_cast<std::uint8_t>((p0 & 0x0Fu) | ((p1 & 0x0Fu) << 4));
                        g_twiddle_stage_4bpp[idx1] = static_cast<std::uint8_t>((p0 >> 4) | (p1 & 0xF0u));
                    }
                }
                if (need_sync)
                    ensure_render_idle();
                sq_cpy(slot.vram_addr[buf], g_twiddle_stage_4bpp, sizeof(g_twiddle_stage_4bpp));
            } else {
                if (need_sync)
                    ensure_render_idle();
                if (mode == 1)
                    twiddle_page_8bpp(page_x, page_y, slot.vram_addr[buf]);
                else
                    twiddle_page_15bpp(page_x, page_y, slot.vram_addr[buf]);
            }
        } else {
            const std::size_t block_bytes = (mode == 0) ? 128u : (mode == 1 ? 256u : 512u);
            std::uint32_t dst_offsets[96];
            int count = 0;
            for (int w = 0; w < 4; ++w) {
                std::uint64_t m = dmask[w];
                while (m) {
                    const int bit = __builtin_ctzll(m);
                    m &= m - 1u;
                    const int idx = w * 64 + bit;
                    const int bx = idx & 15;
                    const int by = idx >> 4;
                    const std::uint32_t morton_block = static_cast<std::uint32_t>(g_twiddle_y[by] | g_twiddle_x[bx]);
                    dst_offsets[count] = morton_block * static_cast<std::uint32_t>(block_bytes);
                    std::uint8_t *stage_ptr = g_twiddle_stage_4bpp + static_cast<std::size_t>(count) * block_bytes;
                    if (mode == 0)
                        twiddle_block_4bpp_to_stage(page_x, page_y, bx, by, stage_ptr);
                    else if (mode == 1)
                        twiddle_block_8bpp_to_stage(page_x, page_y, bx, by, stage_ptr);
                    else
                        twiddle_block_15bpp_to_stage(page_x, page_y, bx, by,
                                                     reinterpret_cast<std::uint16_t *>(stage_ptr));
                    ++count;
                }
            }
            if (need_sync)
                ensure_render_idle();
            auto *dst_bytes = reinterpret_cast<std::uint8_t *>(slot.vram_addr[buf]);
            for (int i = 0; i < count; ++i)
                sq_cpy(dst_bytes + dst_offsets[i], g_twiddle_stage_4bpp + static_cast<std::size_t>(i) * block_bytes,
                       block_bytes);
        }

        slot.dirty_mask[buf][0] = slot.dirty_mask[buf][1] = slot.dirty_mask[buf][2] = slot.dirty_mask[buf][3] = 0;
        slot.buf_last_frame[buf] = cur_stamp;
        return slot.vram_addr[buf];
    }

    std::uint32_t clut_generation(int mode, std::uint16_t clut) const {
        const std::uint32_t y = (clut >> 6) & 511u;
        if (y < 480u)
            return clut_row_gen_[y];
        const std::uint32_t base = (y - 480u) * 64u;
        const std::uint32_t x_slot = clut & 0x3Fu;
        if (mode == 0)
            return clut_slot_gen_[base + x_slot];
        std::uint32_t sum = 0;
        const std::uint32_t end = std::min<std::uint32_t>(64u, x_slot + 16u);
        for (std::uint32_t s = x_slot; s < end; ++s)
            sum += clut_slot_gen_[base + s];
        return sum;
    }

    static std::uint32_t make_pal_key(std::uint16_t clut, bool semi) {
        return static_cast<std::uint32_t>(clut) | (semi ? 0x10000u : 0u);
    }

    static std::size_t pal4_lut_hash(std::uint32_t key) {
        return ((key * 2654435761u) >> 24) & 255u;
    }

    static std::uint32_t hash_pal4_words(const std::uint16_t *words, bool semi) {
        std::uint32_t h = semi ? 0x811C9DC5u : 0x01000193u;
        const auto *w32 = reinterpret_cast<const std::uint32_t *>(words);
        for (int i = 0; i < 8; ++i)
            h = (h ^ w32[i]) * 16777619u;
        return h;
    }

    static std::uint32_t cmd_uv_area(const DrawCmd &cmd) {
        std::uint16_t u_min = cmd.u[0], u_max = cmd.u[0];
        std::uint16_t v_min = cmd.v[0], v_max = cmd.v[0];
        for (int i = 1; i < 4; ++i) {
            if (cmd.u[i] < u_min) u_min = cmd.u[i];
            if (cmd.u[i] > u_max) u_max = cmd.u[i];
            if (cmd.v[i] < v_min) v_min = cmd.v[i];
            if (cmd.v[i] > v_max) v_max = cmd.v[i];
        }
        const std::uint32_t w = (u_max > u_min) ? static_cast<std::uint32_t>(u_max - u_min) : 1u;
        const std::uint32_t h = (v_max > v_min) ? static_cast<std::uint32_t>(v_max - v_min) : 1u;
        return w * h;
    }

    int find_or_insert_pal4(std::uint16_t clut, bool semi, std::uint32_t area) {
        const std::uint32_t key = make_pal_key(clut, semi);
        std::size_t slot = pal4_lut_hash(key);
        for (int probe = 0; probe < 256; ++probe) {
            PalLutEntry &e = pal4_lut_[slot];
            if (e.gen != pal4_lut_gen_) {
                e.gen = pal4_lut_gen_;
                e.key = key;
                const std::uint32_t offset = (static_cast<std::uint32_t>(clut) << 4) & 0x7FFF0u;
                const std::uint16_t *src = gex::vram.data() + offset;
                const std::uint32_t chash = hash_pal4_words(src, semi);
                const std::uint8_t s8 = semi ? 1u : 0u;
                // Deduplicate identical 16-color palettes across distinct VRAM CLUT addresses.
                for (int i = 0; i < pal4_cand_count_; ++i) {
                    Pal4Cand &c = pal4_cands_[i];
                    if (c.semi == s8 && c.content_hash == chash && std::memcmp(c.words, src, 32u) == 0) {
                        c.area += area;
                        e.idx = static_cast<std::int16_t>(i);
                        return i;
                    }
                }
                if (pal4_cand_count_ < 256) {
                    const int idx = pal4_cand_count_++;
                    Pal4Cand &c = pal4_cands_[idx];
                    c.content_hash = chash;
                    c.area = area;
                    c.clut = clut;
                    c.semi = s8;
                    std::memcpy(c.words, src, 32u);
                    e.idx = static_cast<std::int16_t>(idx);
                    return idx;
                }
                e.idx = -1;
                return -1;
            }
            if (e.key == key) {
                if (e.idx >= 0)
                    pal4_cands_[e.idx].area += area;
                return e.idx;
            }
            slot = (slot + 1u) & 255u;
        }
        return -1;
    }

    int lookup_pal4_idx(std::uint32_t key) const {
        std::size_t slot = pal4_lut_hash(key);
        for (int probe = 0; probe < 256; ++probe) {
            const PalLutEntry &e = pal4_lut_[slot];
            if (e.gen != pal4_lut_gen_)
                return -1;
            if (e.key == key)
                return e.idx;
            slot = (slot + 1u) & 255u;
        }
        return -1;
    }

    void collect_palettes_from(const std::vector<DrawCmd> &cmds, std::uint32_t seen_pages[3]) {
        for (const auto &cmd : cmds) {
            if (!(cmd.flags & kFlagTextured))
                continue;
            const int mode = (cmd.tpage >> 7) & 3;
            const int px = cmd.tpage & 0xF;
            const int py = (cmd.tpage >> 4) & 1;
            if (mode <= 2) {
                const std::uint32_t bit = 1u << (py * 16 + px);
                if ((seen_pages[mode] & bit) == 0u) {
                    seen_pages[mode] |= bit;
                    ensure_texture_page(mode, px, py);
                }
            }

            const bool semi = (cmd.flags & kFlagSemiTransparent) != 0;
            const std::uint32_t area = cmd_uv_area(cmd);

            if (mode == 0) {
                find_or_insert_pal4(cmd.clut, semi, area);
            } else if (mode == 1) {
                const std::uint32_t key = make_pal_key(cmd.clut, semi);
                bool found = false;
                for (int i = 0; i < pal8_cand_count_; ++i) {
                    if (pal8_cands_[i].key == key) {
                        pal8_cands_[i].area += area;
                        found = true;
                        break;
                    }
                }
                if (!found && pal8_cand_count_ < 16) {
                    Pal8Cand &c = pal8_cands_[pal8_cand_count_++];
                    c.key = key;
                    c.area = area;
                    c.clut = cmd.clut;
                    c.semi = semi ? 1u : 0u;
                }
            }
        }
    }

    void prepare_palettes_and_textures(const std::vector<DrawCmd> &pt, const std::vector<DrawCmd> &tr) {
        pal4_cand_count_ = 0;
        pal8_cand_count_ = 0;
        frame_pal4_count_ = 0;
        frame_pal8_count_ = 0;
        frame_pal4_overflow_ = 0;
        frame_pal8_overflow_ = 0;
        if (++pal4_lut_gen_ == 0) {
            for (auto &e : pal4_lut_)
                e.gen = 0;
            pal4_lut_gen_ = 1;
        }
        std::uint32_t seen_pages[3] = {0u, 0u, 0u};
        collect_palettes_from(pt, seen_pages);
        collect_palettes_from(tr, seen_pages);

        // Order 4bpp and 8bpp candidates by total drawn pixel area descending so the largest/hottest
        // sprites stay in hardware palette RAM and only small/rare sprites spill to the ARGB1555 atlas.
        // Give already-resident 4bpp palettes a 4x hysteresis bonus so borderline palettes near
        // slot #64 stay locked in hardware palette RAM (avoiding ensure_render_idle() stalls & atlas churn).
        int pal4_order[256];
        int pal4_resident_bank[256];
        std::uint32_t pal4_score[256];
        for (int i = 0; i < pal4_cand_count_; ++i) {
            pal4_order[i] = i;
            pal4_cand_bank_[i] = -1;
            const Pal4Cand &cand = pal4_cands_[i];
            int res = -1;
            for (int b = 0; b < 64; ++b) {
                const auto &cache = pal4_cache_[b];
                if (cache.valid && cache.semi == cand.semi && cache.content_hash == cand.content_hash &&
                    std::memcmp(cache.words, cand.words, 32u) == 0) {
                    res = b;
                    break;
                }
            }
            pal4_resident_bank[i] = res;
            pal4_score[i] = (res >= 0) ? (cand.area << 2) : cand.area;
        }
        if (pal4_cand_count_ > 1) {
            std::sort(pal4_order, pal4_order + pal4_cand_count_,
                      [&](int a, int b) { return pal4_score[a] > pal4_score[b]; });
        }

        int pal8_order[16];
        for (int i = 0; i < pal8_cand_count_; ++i) {
            pal8_order[i] = i;
            pal8_cand_bank_[i] = -1;
        }
        if (pal8_cand_count_ > 1) {
            std::sort(pal8_order, pal8_order + pal8_cand_count_,
                      [&](int a, int b) { return pal8_cands_[a].area > pal8_cands_[b].area; });
        }

        // Trade off 8bpp hardware banks (each costs 16 4bpp banks) against overflowing 4bpp palettes:
        // demote small 8bpp palettes to the atlas whenever freeing 16 4bpp banks saves more work.
        int keep8 = std::min(4, pal8_cand_count_);
        while (keep8 > 0 && pal4_cand_count_ > (4 - keep8) * 16) {
            const int start4 = (4 - keep8) * 16;
            const int end4 = std::min(pal4_cand_count_, start4 + 16);
            std::uint32_t freed_4bpp_area = 0;
            for (int j = start4; j < end4; ++j)
                freed_4bpp_area += pal4_cands_[pal4_order[j]].area;
            const std::uint32_t p8_area = pal8_cands_[pal8_order[keep8 - 1]].area;
            if (freed_4bpp_area * 2u > p8_area)
                --keep8;
            else
                break;
        }

        frame_pal8_count_ = keep8;
        frame_pal8_overflow_ = pal8_cand_count_ - keep8;
        const int min8_bank = 4 - keep8;
        const int max4_banks = std::max(0, min8_bank * 16);
        frame_pal4_count_ = std::min(pal4_cand_count_, max4_banks);
        frame_pal4_overflow_ = pal4_cand_count_ - frame_pal4_count_;

        // 8bpp sticky bank assignment within [min8_bank .. 3].
        bool bank8_used[4] = {false, false, false, false};
        for (int i = 0; i < frame_pal8_count_; ++i) {
            const int ci = pal8_order[i];
            const std::uint32_t key = pal8_cands_[ci].key;
            for (int b = 3; b >= min8_bank; --b) {
                if (!bank8_used[b] && pal8_cache_[b].valid && pal8_cache_[b].key == key) {
                    pal8_cand_bank_[ci] = b;
                    bank8_used[b] = true;
                    break;
                }
            }
        }
        for (int i = 0; i < frame_pal8_count_; ++i) {
            const int ci = pal8_order[i];
            if (pal8_cand_bank_[ci] >= 0)
                continue;
            for (int b = 3; b >= min8_bank; --b) {
                if (!bank8_used[b]) {
                    pal8_cand_bank_[ci] = b;
                    bank8_used[b] = true;
                    break;
                }
            }
        }
        for (int i = 0; i < frame_pal8_count_; ++i) {
            const int ci = pal8_order[i];
            const int bank = pal8_cand_bank_[ci];
            const Pal8Cand &cand = pal8_cands_[ci];
            const std::uint32_t row_gen = clut_generation(1, cand.clut);
            auto &cache = pal8_cache_[bank];
            if (!cache.valid || cache.key != cand.key || cache.gen != row_gen) {
                ensure_render_idle();
                const std::uint16_t *src = gex::vram.data() + clut_offset_8bpp(cand.clut);
                const std::uint32_t base = static_cast<std::uint32_t>(bank) * 256u;
                const bool semi = cand.semi != 0;
                for (std::uint32_t c = 0; c < 256u; ++c)
                    pvr_set_pal_entry(base + c, ps1_to_argb8888(src[c], semi));
                cache.key = cand.key;
                cache.gen = row_gen;
                cache.valid = true;
                for (int j = 0; j < 16; ++j)
                    pal4_cache_[bank * 16 + j].valid = false;
            }
        }

        // 4bpp sticky bank assignment within [0 .. max4_banks - 1], matched by exact palette content.
        bool bank4_used[64] = {};
        for (int i = 0; i < frame_pal4_count_; ++i) {
            const int ci = pal4_order[i];
            const int res = pal4_resident_bank[ci];
            if (res >= 0 && res < max4_banks && !bank4_used[res]) {
                pal4_cand_bank_[ci] = res;
                bank4_used[res] = true;
            }
        }
        for (int i = 0; i < frame_pal4_count_; ++i) {
            const int ci = pal4_order[i];
            if (pal4_cand_bank_[ci] >= 0)
                continue;
            for (int b = 0; b < max4_banks; ++b) {
                if (!bank4_used[b]) {
                    pal4_cand_bank_[ci] = b;
                    bank4_used[b] = true;
                    break;
                }
            }
        }
        for (int i = 0; i < frame_pal4_count_; ++i) {
            const int ci = pal4_order[i];
            const int bank = pal4_cand_bank_[ci];
            const Pal4Cand &cand = pal4_cands_[ci];
            auto &cache = pal4_cache_[bank];
            if (!cache.valid || cache.semi != cand.semi || cache.content_hash != cand.content_hash ||
                std::memcmp(cache.words, cand.words, 32u) != 0) {
                ensure_render_idle();
                const std::uint32_t base = static_cast<std::uint32_t>(bank) * 16u;
                const bool semi = cand.semi != 0;
                for (std::uint32_t c = 0; c < 16u; ++c)
                    pvr_set_pal_entry(base + c, ps1_to_argb8888(cand.words[c], semi));
                cache.content_hash = cand.content_hash;
                cache.semi = cand.semi;
                std::memcpy(cache.words, cand.words, 32u);
                cache.valid = true;
                pal8_cache_[bank >> 4].valid = false;
            }
        }

        // Pre-swap double-buffered atlases between frames when nearly full so a single frame never
        // evicts its own entries or overwrites a buffer still being rasterized by the ISP.
        if (atlas_pt_.vram[0] && (atlas_pt_.cursor_y > (kAtlasPtH - 96) || atlas_pt_.used > (kAtlasTableSize - 128))) {
            ensure_render_idle();
            swap_and_reset_atlas(atlas_pt_);
        }
        if (atlas_tr_.vram[0] && (atlas_tr_.cursor_y > (kAtlasTrH - 64) || atlas_tr_.used > (kAtlasTableSize - 128))) {
            ensure_render_idle();
            swap_and_reset_atlas(atlas_tr_);
        }

        has_pt_bilinear_tr_ = false;
        prepare_atlas_remaps(pt, false, pt_remap_);
        prepare_atlas_remaps(tr, true, tr_remap_);
    }

    void prepare_atlas_remaps(const std::vector<DrawCmd> &cmds, bool is_tr, std::vector<AtlasRemap> &remaps) {
        remaps.resize(cmds.size());
        const bool any_overflow = (frame_pal4_overflow_ > 0 || frame_pal8_overflow_ > 0);
        for (std::size_t i = 0; i < cmds.size(); ++i) {
            AtlasRemap &r = remaps[i];
            r.active = false;
            r.bilinear_tr = false;
            r.bank = -1;
            const auto &cmd = cmds[i];
            if (!(cmd.flags & kFlagTextured))
                continue;
            const int mode = (cmd.tpage >> 7) & 3;
            const bool semi = (cmd.flags & kFlagSemiTransparent) != 0;

            // Promote minified small axis-aligned PT sprites (such as scaled UI glyphs) to the
            // 1px-transparent-padded ARGB4444 bilinear atlas so 1px outlines blend smoothly
            // instead of dropping rows/columns under point sampling.
            if (!is_tr && (mode == 0 || mode == 1) && cmd.x[0] == cmd.x[2] && cmd.x[1] == cmd.x[3] &&
                cmd.y[0] == cmd.y[1] && cmd.y[2] == cmd.y[3]) {
                const int tex_w = std::abs(static_cast<int>(cmd.u[1]) - static_cast<int>(cmd.u[0]));
                const int tex_h = std::abs(static_cast<int>(cmd.v[2]) - static_cast<int>(cmd.v[0]));
                const int quad_w = std::abs(static_cast<int>(cmd.x[1]) - static_cast<int>(cmd.x[0]));
                const int quad_h = std::abs(static_cast<int>(cmd.y[2]) - static_cast<int>(cmd.y[0]));
                if (tex_w > 0 && tex_h > 0 && tex_w <= 32 && tex_h <= 32 &&
                    (quad_w < tex_w || quad_h < tex_h)) {
                    if (bake_to_atlas(cmd, true, r, true)) {
                        has_pt_bilinear_tr_ = true;
                        continue;
                    }
                }
            }

            if (mode == 0) {
                const int bank = find_pal4_bank(cmd.clut, semi);
                r.bank = static_cast<std::int8_t>(bank);
                if (bank < 0 && any_overflow)
                    bake_to_atlas(cmd, is_tr, r);
            } else if (mode == 1) {
                const int bank = find_pal8_bank(cmd.clut, semi);
                r.bank = static_cast<std::int8_t>(bank);
                if (bank < 0 && any_overflow)
                    bake_to_atlas(cmd, is_tr, r);
            }
        }
    }

    int find_pal4_bank(std::uint16_t clut, bool semi) const {
        const int idx = lookup_pal4_idx(make_pal_key(clut, semi));
        if (idx >= 0 && idx < pal4_cand_count_)
            return pal4_cand_bank_[idx];
        return -1;
    }

    int find_pal8_bank(std::uint16_t clut, bool semi) const {
        const std::uint32_t key = make_pal_key(clut, semi);
        for (int i = 0; i < pal8_cand_count_; ++i) {
            if (pal8_cands_[i].key == key)
                return pal8_cand_bank_[i];
        }
        return -1;
    }

    inline std::uint32_t apply_freeze_fade(std::uint32_t argb) const {
        if (!viewport_.freeze_frame)
            return argb;
        const unsigned fr = gPaletteFadeInitialBlue >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialBlue) * 2u;
        const unsigned fg = gPaletteFadeInitialGreen >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialGreen) * 2u;
        const unsigned fb = gPaletteFadeInitialRed >= 0x80 ? 256u : static_cast<unsigned>(gPaletteFadeInitialRed) * 2u;
        if (fr == 256u && fg == 256u && fb == 256u)
            return argb;
        const unsigned a = (argb >> 24) & 0xFFu;
        const unsigned r = (((argb >> 16) & 0xFFu) * fr) >> 8;
        const unsigned g = (((argb >> 8) & 0xFFu) * fg) >> 8;
        const unsigned b = ((argb & 0xFFu) * fb) >> 8;
        return (a << 24) | (r << 16) | (g << 8) | b;
    }

    inline void emit_quad_dr(pvr_dr_state_t &dr, const DrawCmd &cmd, float sx, float sy, float y_off, float z,
                             bool full_step, const AtlasRemap *remap = nullptr, std::uint32_t argb_override = 0) const {
        const bool textured = (cmd.flags & kFlagTextured) != 0;
        const std::uint32_t argb = apply_freeze_fade(argb_override ? argb_override : cmd.argb);
        const bool use_atlas = (remap && remap->active);
        const int dx = full_step ? static_cast<int>(cmd.step_dx) : 0;
        const int dy = full_step ? static_cast<int>(cmd.step_dy) : 0;
        std::uint16_t u_lo = 0, u_hi = 0, v_lo = 0, v_hi = 0;
        float u_min_f = 0.0f, u_max_f = 0.0f, v_min_f = 0.0f, v_max_f = 0.0f;
        if (textured) {
            const bool axis_aligned =
                (cmd.x[0] == cmd.x[2] && cmd.x[1] == cmd.x[3] && cmd.y[0] == cmd.y[1] && cmd.y[2] == cmd.y[3]);
            if (cmd.u[0] == cmd.u[2] && cmd.u[1] == cmd.u[3] && cmd.v[0] == cmd.v[1] && cmd.v[2] == cmd.v[3]) {
                u_lo = (cmd.u[0] < cmd.u[1]) ? cmd.u[0] : cmd.u[1];
                u_hi = (cmd.u[0] < cmd.u[1]) ? cmd.u[1] : cmd.u[0];
                v_lo = (cmd.v[0] < cmd.v[2]) ? cmd.v[0] : cmd.v[2];
                v_hi = (cmd.v[0] < cmd.v[2]) ? cmd.v[2] : cmd.v[0];
            } else {
                u_lo = u_hi = cmd.u[0];
                v_lo = v_hi = cmd.v[0];
                for (int i = 1; i < 4; ++i) {
                    if (cmd.u[i] < u_lo) u_lo = cmd.u[i];
                    if (cmd.u[i] > u_hi) u_hi = cmd.u[i];
                    if (cmd.v[i] < v_lo) v_lo = cmd.v[i];
                    if (cmd.v[i] > v_hi) v_hi = cmd.v[i];
                }
            }
            // Rotated quads can overshoot a 1/256-texel inset due to subpixel interpolation
            // precision and bleed into adjacent tightly packed VRAM sprites. Padded bilinear
            // atlas quads have a 1px transparent gutter and need no inset; keep 1/256 for
            // other axis-aligned quads.
            const float uv_inset = (use_atlas && remap->bilinear_tr) ? 0.0f : (!axis_aligned ? 0.5f : (1.0f / 256.0f));
            u_min_f = static_cast<float>(u_lo) + (u_hi > u_lo ? uv_inset : 0.0f);
            u_max_f = static_cast<float>(u_hi) - (u_hi > u_lo ? uv_inset : 0.0f);
            v_min_f = static_cast<float>(v_lo) + (v_hi > v_lo ? uv_inset : 0.0f);
            v_max_f = static_cast<float>(v_hi) - (v_hi > v_lo ? uv_inset : 0.0f);
        }
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = static_cast<float>(static_cast<int>(cmd.x[i]) + dx) * sx;
            v->y = static_cast<float>(static_cast<int>(cmd.y[i]) + dy) * sy + y_off;
            v->z = z;
            if (!textured) {
                v->u = 0.0f;
                v->v = 0.0f;
            } else {
                const float uf = (cmd.u[i] == u_lo) ? u_min_f : ((cmd.u[i] == u_hi) ? u_max_f : static_cast<float>(cmd.u[i]));
                const float vf = (cmd.v[i] == v_lo) ? v_min_f : ((cmd.v[i] == v_hi) ? v_max_f : static_cast<float>(cmd.v[i]));
                if (use_atlas) {
                    const float inv_w = remap->is_tr ? kInvAtlasTrW : kInvAtlasPtW;
                    const float inv_h = remap->is_tr ? kInvAtlasTrH : kInvAtlasPtH;
                    v->u = (static_cast<float>(remap->ax) + (uf - static_cast<float>(remap->u0))) * inv_w;
                    v->v = (static_cast<float>(remap->ay) + (vf - static_cast<float>(remap->v0))) * inv_h;
                } else {
                    v->u = uf * kInv256;
                    v->v = vf * kInv256;
                }
            }
            v->argb = argb;
            v->oargb = 0;
            pvr_dr_commit(v);
        }
    }

    void submit_clip_bar(float x0, float x1, float z) {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *hdr = hdr_op_untex_;
        pvr_dr_commit(hdr);

        const float xs[4] = {x0, x1, x0, x1};
        const float ys[4] = {0.0f, 0.0f, static_cast<float>(kScreenHeight), static_cast<float>(kScreenHeight)};
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = xs[i];
            v->y = ys[i];
            v->z = z;
            v->u = 0.0f;
            v->v = 0.0f;
            v->argb = 0xFF000000u;
            v->oargb = 0;
            pvr_dr_commit(v);
        }
        pvr_dr_finish();
    }

    void submit_untextured_list(const std::vector<DrawCmd> &cmds, const pvr_poly_hdr_t &hdr_template, float sx, float sy,
                                float y_off, bool full_step) {
        if (cmds.empty())
            return;
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *hdr = hdr_template;
        pvr_dr_commit(hdr);
        for (const auto &cmd : cmds) {
            const float z = 1.0f + static_cast<float>(cmd.order_index) * 0.001f;
            emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step);
        }
        pvr_dr_finish();
    }

    std::uint32_t build_mode3(const DrawCmd &cmd, int bank) {
        const int mode = (cmd.tpage >> 7) & 3;
        const int px = cmd.tpage & 0xF;
        const int py = (cmd.tpage >> 4) & 1;
        if (mode > 2)
            return 0;
        auto &slot = pages_[mode][py * 16 + px];
        const pvr_ptr_t addr = slot.vram_addr[slot.active_buf];
        if (!addr)
            return 0;
        // Full-step presentation can reuse preparation from the preceding half-step.
        slot.buf_last_frame[slot.active_buf] = frame_count_ + 1u;
        std::uint32_t m3 = to_pvr_txr_ptr(addr);
        if (mode == 0) {
            m3 |= PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(bank >= 0 ? bank : 0);
        } else if (mode == 1) {
            m3 |= PVR_TXRFMT_PAL8BPP | PVR_TXRFMT_8BPP_PAL(bank >= 0 ? bank : 3);
        } else {
            m3 |= PVR_TXRFMT_ARGB1555;
        }
        return m3;
    }

    bool submit_textured_list(const std::vector<DrawCmd> &cmds, const pvr_poly_hdr_t &hdr_template, bool /*is_tr*/,
                              float sx, float sy, float y_off, bool full_step) {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        std::uint32_t last_m2 = 0xFFFFFFFFu;
        std::uint32_t last_m3 = 0xFFFFFFFFu;
        pvr_poly_hdr_t cur = hdr_template;
        bool has_overbright = false;
        for (std::size_t i = 0; i < cmds.size(); ++i) {
            const auto &cmd = cmds[i];
            const AtlasRemap *entry = (i < pt_remap_.size()) ? &pt_remap_[i] : nullptr;
            if (entry && entry->bilinear_tr)
                continue;
            if (cmd.oargb)
                has_overbright = true;
            const AtlasRemap *remap = (entry && entry->active) ? entry : nullptr;
            if (remap) {
                const pvr_poly_hdr_t &atlas_hdr = atlas_pt_.hdr[remap->buf];
                if (atlas_hdr.mode2 != last_m2 || atlas_hdr.mode3 != last_m3) {
                    auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                    *hdr = atlas_hdr;
                    pvr_dr_commit(hdr);
                    last_m2 = atlas_hdr.mode2;
                    last_m3 = atlas_hdr.mode3;
                }
            } else {
                const std::uint32_t m3 = build_mode3(cmd, entry ? entry->bank : -1);
                if (!m3) {
                    ++accum_skip_;
                    continue;
                }
                if (cur.mode2 != last_m2 || m3 != last_m3) {
                    cur.mode3 = m3;
                    auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                    *hdr = cur;
                    pvr_dr_commit(hdr);
                    last_m2 = cur.mode2;
                    last_m3 = m3;
                }
            }
            const float z = 1.0f + static_cast<float>(cmd.order_index) * 0.001f;
            emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step, remap);
        }
        pvr_dr_finish();
        return has_overbright;
    }

    // Multiplicative >1.0x overbright pass for PT quads: adds tex * ((mod - 0x80) * 2)
    // using SRCALPHA/ONE at the exact same Z so black texels stay black and occluded pixels fail GEQUAL.
    void submit_overbright_pt_list(const std::vector<DrawCmd> &cmds, float sx, float sy, float y_off, bool full_step) {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        std::uint32_t last_m2 = 0xFFFFFFFFu;
        std::uint32_t last_m3 = 0xFFFFFFFFu;
        pvr_poly_hdr_t cur = hdr_tr_overbright_;
        for (std::size_t i = 0; i < cmds.size(); ++i) {
            const auto &cmd = cmds[i];
            if (!cmd.oargb)
                continue;
            const AtlasRemap *entry = (i < pt_remap_.size()) ? &pt_remap_[i] : nullptr;
            if (entry && entry->bilinear_tr)
                continue;
            const AtlasRemap *remap = (entry && entry->active) ? entry : nullptr;
            if (remap) {
                const pvr_poly_hdr_t &atlas_hdr = atlas_pt_.overbright_hdr[remap->buf];
                if (atlas_hdr.mode2 != last_m2 || atlas_hdr.mode3 != last_m3) {
                    auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                    *hdr = atlas_hdr;
                    pvr_dr_commit(hdr);
                    last_m2 = atlas_hdr.mode2;
                    last_m3 = atlas_hdr.mode3;
                }
            } else {
                const std::uint32_t m3 = build_mode3(cmd, entry ? entry->bank : -1);
                if (!m3)
                    continue;
                if (cur.mode2 != last_m2 || m3 != last_m3) {
                    cur.mode3 = m3;
                    auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                    *hdr = cur;
                    pvr_dr_commit(hdr);
                    last_m2 = cur.mode2;
                    last_m3 = m3;
                }
            }
            const float z = 1.0f + static_cast<float>(cmd.order_index) * 0.001f;
            emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step, remap, 0xFF000000u | cmd.oargb);
        }
        pvr_dr_finish();
    }

    void submit_bilinear_pt_list(const std::vector<DrawCmd> &cmds, float sx, float sy, float y_off, bool full_step) {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        std::uint32_t last_m2 = 0xFFFFFFFFu;
        std::uint32_t last_m3 = 0xFFFFFFFFu;
        for (std::size_t i = 0; i < cmds.size(); ++i) {
            const AtlasRemap *remap = (i < pt_remap_.size() && pt_remap_[i].bilinear_tr) ? &pt_remap_[i] : nullptr;
            if (!remap)
                continue;
            const auto &cmd = cmds[i];
            const pvr_poly_hdr_t &atlas_hdr = atlas_tr_.hdr_bilinear[remap->buf];
            if (atlas_hdr.mode2 != last_m2 || atlas_hdr.mode3 != last_m3) {
                auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                *hdr = atlas_hdr;
                pvr_dr_commit(hdr);
                last_m2 = atlas_hdr.mode2;
                last_m3 = atlas_hdr.mode3;
            }
            const float z = 1.0f + static_cast<float>(cmd.order_index) * 0.001f;
            emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step, remap);
            if (cmd.oargb) {
                const pvr_poly_hdr_t &ob_hdr = atlas_tr_.overbright_hdr_bilinear[remap->buf];
                if (ob_hdr.mode2 != last_m2 || ob_hdr.mode3 != last_m3) {
                    auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                    *hdr = ob_hdr;
                    pvr_dr_commit(hdr);
                    last_m2 = ob_hdr.mode2;
                    last_m3 = ob_hdr.mode3;
                }
                emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step, remap, 0xFF000000u | cmd.oargb);
            }
        }
        pvr_dr_finish();
    }

    void submit_translucent_list(const std::vector<DrawCmd> &cmds, float sx, float sy, float y_off, bool full_step) {
        pvr_dr_state_t dr;
        pvr_dr_init(&dr);
        int last_state = -1; // 0 = untex, 1 = tex, 2 = atlas
        std::uint32_t last_m2 = 0xFFFFFFFFu;
        std::uint32_t last_m3 = 0xFFFFFFFFu;

        for (std::size_t i = 0; i < cmds.size(); ++i) {
            const auto &cmd = cmds[i];
            const bool tex = (cmd.flags & kFlagTextured) != 0;
            const AtlasRemap *entry = (tex && i < tr_remap_.size()) ? &tr_remap_[i] : nullptr;
            const AtlasRemap *remap = (entry && entry->active) ? entry : nullptr;
            pvr_poly_hdr_t cur = remap ? atlas_tr_.hdr[remap->buf] : (tex ? hdr_tr_tex_ : hdr_tr_untex_);
            // Untextured draws use vertex alpha; paletted textures use the ARGB8888 CLUT.
            cur.m2.blend_src = PVR_BLEND_SRCALPHA;
            cur.m2.blend_dst = PVR_BLEND_INVSRCALPHA;

            std::uint32_t m3 = cur.mode3;
            if (tex && !remap) {
                m3 = build_mode3(cmd, entry ? entry->bank : -1);
                if (!m3) {
                    ++accum_skip_;
                    continue;
                }
                cur.mode3 = m3;
            }

            const int state = remap ? 2 : (tex ? 1 : 0);
            if (state != last_state || cur.mode2 != last_m2 || (tex && m3 != last_m3)) {
                auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                *hdr = cur;
                pvr_dr_commit(hdr);
                last_state = state;
                last_m2 = cur.mode2;
                last_m3 = m3;
            }
            const float z = 1.0f + static_cast<float>(cmd.order_index) * 0.001f;
            emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step, remap);

            if (tex && cmd.oargb) {
                cur.m2.blend_src = PVR_BLEND_SRCALPHA;
                cur.m2.blend_dst = PVR_BLEND_ONE;
                auto *hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
                *hdr = cur;
                pvr_dr_commit(hdr);
                last_m2 = cur.mode2;
                emit_quad_dr(dr, cmd, sx, sy, y_off, z, full_step, remap, (cmd.argb & 0xFF000000u) | cmd.oargb);
            }
        }
        pvr_dr_finish();
    }

    static constexpr int kHudFontWidth = 128;
    static constexpr int kHudFontHeight = 16;
    static constexpr int kHudGlyphSize = 8;
    static constexpr int kHudGlyphsPerRow = kHudFontWidth / kHudGlyphSize;
    static constexpr char kHudGlyphChars[] = "0123456789.FPSmsLXY-";

    void init_perf_hud() {
        static constexpr std::uint8_t kGlyphs[][7] = {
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
        };
        constexpr int glyph_count = sizeof(kGlyphs) / sizeof(kGlyphs[0]);
        static_assert(glyph_count == sizeof(kHudGlyphChars) - 1);
        static_assert(glyph_count <= kHudGlyphsPerRow * (kHudFontHeight / kHudGlyphSize));

        alignas(32) std::uint16_t tex[kHudFontWidth * kHudFontHeight]{};
        hud_font_vram_ = pvr_mem_malloc(sizeof(tex));
        if (!hud_font_vram_)
            return;

        for (int g = 0; g < glyph_count; ++g) {
            const int gx = (g % kHudGlyphsPerRow) * kHudGlyphSize;
            const int gy = (g / kHudGlyphsPerRow) * kHudGlyphSize;
            for (int row = 0; row < 7; ++row) {
                const std::uint8_t bits = kGlyphs[g][row];
                for (int col = 0; col < 5; ++col) {
                    if (bits & (0x10u >> col)) {
                        tex[(gy + row + 1) * kHudFontWidth + gx + col + 2] = 0x8000u; // 1px black drop shadow
                    }
                }
            }
            for (int row = 0; row < 7; ++row) {
                const std::uint8_t bits = kGlyphs[g][row];
                for (int col = 0; col < 5; ++col) {
                    if (bits & (0x10u >> col)) {
                        tex[(gy + row) * kHudFontWidth + gx + col + 1] = 0xFFFFu; // crisp opaque white glyph
                    }
                }
            }
        }
        sq_cpy(hud_font_vram_, tex, sizeof(tex));

        pvr_poly_cxt_t cxt;
        pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY, PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED, kHudFontWidth,
                         kHudFontHeight, hud_font_vram_, PVR_FILTER_NONE);
        cxt.gen.culling = PVR_CULLING_NONE;
        cxt.depth.comparison = PVR_DEPTHCMP_GEQUAL;
        cxt.depth.write = PVR_DEPTHWRITE_DISABLE;
        cxt.blend.src = PVR_BLEND_SRCALPHA;
        cxt.blend.dst = PVR_BLEND_INVSRCALPHA;
        cxt.gen.shading = PVR_SHADE_FLAT;
        cxt.txr.env = PVR_TXRENV_MODULATE;
        cxt.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&hdr_hud_font_, &cxt);

        std::snprintf(hud_text_, sizeof(hud_text_), "0.0FPS 0.0ms");
        hud_argb_ = 0xFFFFFFFFu;
        hud_last_us_ = timer_us_gettime64();
        hud_frames_ = 0;
    }

    void update_perf_hud() {
        ++hud_frames_;
        const std::uint64_t now = timer_us_gettime64();
        if (hud_last_us_ == 0) {
            hud_last_us_ = now;
            return;
        }
        const std::uint64_t dt_us = now - hud_last_us_;
        if (dt_us < 250000u)
            return;
        const std::uint32_t fps_x10 = static_cast<std::uint32_t>((static_cast<std::uint64_t>(hud_frames_) * 10000000u) / dt_us);
        const std::uint32_t ft_x10 =
            static_cast<std::uint32_t>((dt_us * 10u + static_cast<std::uint64_t>(hud_frames_) * 500u) /
                                       (static_cast<std::uint64_t>(hud_frames_) * 1000u));
        std::snprintf(hud_text_, sizeof(hud_text_), "%u.%uFPS %u.%ums",
                      static_cast<unsigned>(fps_x10 / 10u), static_cast<unsigned>(fps_x10 % 10u),
                      static_cast<unsigned>(ft_x10 / 10u), static_cast<unsigned>(ft_x10 % 10u));
        if (fps_x10 >= 500u)
            hud_argb_ = 0xFFFFFFFFu; // white >= 50 fps
        else if (fps_x10 >= 280u)
            hud_argb_ = 0xFFFFFF60u; // yellow 28..50 fps
        else
            hud_argb_ = 0xFFFF6060u; // red < 28 fps
        hud_last_us_ = now;
        hud_frames_ = 0;
    }

    void submit_perf_hud() {
        const std::size_t len = std::strlen(hud_text_);
        if (len == 0)
            return;
        char location[32]{};
        if (gLevelLoadedLevelIndex >= 0 && gLevelLoadedLevelIndex == gCurrentLevelIndex && gLevelTileDrawingEnabled &&
            gBlockAnims && gBlockAnims->map && gPlayerObject) {
            std::snprintf(location, sizeof(location), "L%d X%d Y%d", gLevelLoadedLevelIndex,
                          static_cast<int>(gPlayerObject->gob_xpos >> 16),
                          static_cast<int>(gPlayerObject->gob_ypos >> 16));
        }
        const std::size_t location_len = std::strlen(location);
        constexpr float kCharStep = 7.0f;
        const float text_w = static_cast<float>(std::max(len, location_len)) * kCharStep;
        const float box_w = text_w + 6.0f;
        const float box_x = static_cast<float>(kScreenWidth) * 0.5f - box_w * 0.5f;
        constexpr float kBoxY = 10.0f;
        const float box_h = location_len ? 21.0f : 11.0f;

        pvr_dr_state_t dr;
        pvr_dr_init(&dr);

        // Semi-transparent dark backdrop pill.
        auto *bg_hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *bg_hdr = hdr_tr_untex_;
        bg_hdr->m2.blend_src = PVR_BLEND_SRCALPHA;
        bg_hdr->m2.blend_dst = PVR_BLEND_INVSRCALPHA;
        pvr_dr_commit(bg_hdr);
        const float bxs[4] = {box_x, box_x + box_w, box_x, box_x + box_w};
        const float bys[4] = {kBoxY, kBoxY, kBoxY + box_h, kBoxY + box_h};
        for (int i = 0; i < 4; ++i) {
            auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
            v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
            v->x = bxs[i];
            v->y = bys[i];
            v->z = 999.4f;
            v->u = 0.0f;
            v->v = 0.0f;
            v->argb = 0x98000000u;
            v->oargb = 0u;
            pvr_dr_commit(v);
        }

        // Crisp 5x7 glyphs with 1px baked drop shadow.
        auto *fg_hdr = reinterpret_cast<pvr_poly_hdr_t *>(pvr_dr_target(dr));
        *fg_hdr = hdr_hud_font_;
        pvr_dr_commit(fg_hdr);

        submit_hud_line(dr, hud_text_, len, kCharStep, kBoxY + 2.0f, hud_argb_);
        if (location_len)
            submit_hud_line(dr, location, location_len, kCharStep, kBoxY + 12.0f, 0xFFFFFFFFu);
        pvr_dr_finish();
    }

    static void submit_hud_line(pvr_dr_state_t &dr, const char *text, std::size_t len, float step, float y,
                                std::uint32_t color) {
        float cx = (static_cast<float>(kScreenWidth) - static_cast<float>(len) * step) * 0.5f;
        for (std::size_t idx = 0; idx < len; ++idx) {
            if (const char *glyph = std::strchr(kHudGlyphChars, text[idx])) {
                const int g = static_cast<int>(glyph - kHudGlyphChars);
                const int gx = (g % kHudGlyphsPerRow) * kHudGlyphSize;
                const int gy = (g / kHudGlyphsPerRow) * kHudGlyphSize;
                const float u0 = static_cast<float>(gx) / kHudFontWidth;
                const float u1 = static_cast<float>(gx + kHudGlyphSize) / kHudFontWidth;
                const float v0 = static_cast<float>(gy) / kHudFontHeight;
                const float v1 = static_cast<float>(gy + kHudGlyphSize) / kHudFontHeight;
                const float xs[4] = {cx, cx + kHudGlyphSize, cx, cx + kHudGlyphSize};
                const float ys[4] = {y, y, y + kHudGlyphSize, y + kHudGlyphSize};
                const float us[4] = {u0, u1, u0, u1};
                const float vs[4] = {v0, v0, v1, v1};
                for (int i = 0; i < 4; ++i) {
                    auto *v = reinterpret_cast<pvr_vertex_t *>(pvr_dr_target(dr));
                    v->flags = (i == 3) ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
                    v->x = xs[i];
                    v->y = ys[i];
                    v->z = 999.5f;
                    v->u = us[i];
                    v->v = vs[i];
                    v->argb = color;
                    v->oargb = 0u;
                    pvr_dr_commit(v);
                }
            }
            cx += step;
        }
    }

    pvr_poly_hdr_t hdr_op_untex_{};
    pvr_poly_hdr_t hdr_pt_tex_{};
    pvr_poly_hdr_t hdr_tr_untex_{};
    pvr_poly_hdr_t hdr_tr_tex_{};
    pvr_poly_hdr_t hdr_tr_overbright_{};

    AtlasState atlas_pt_{};
    AtlasState atlas_tr_{};
    std::vector<AtlasRemap> pt_remap_;
    std::vector<AtlasRemap> tr_remap_;
    bool has_pt_bilinear_tr_{false};
    std::uint32_t accum_atlas_bakes_{0};
    std::uint32_t accum_atlas_resets_{0};
    std::uint32_t accum_oom_{0};
    std::uint32_t accum_skip_{0};
    std::uint64_t accum_wait_us_{0};
    std::uint64_t accum_idle_us_{0};
    std::uint64_t accum_prep_us_{0};
    std::uint64_t accum_dr_us_{0};
    std::uint64_t frame_idle_us_{0};
    bool track_idle_timing_{false};

    std::array<std::array<TexturePageSlot, 32>, 3> pages_{};
    std::array<std::uint16_t, 64 * 32> vram_cell_gen_{};
    std::array<std::uint32_t, 512> clut_row_gen_{};
    std::array<std::uint16_t, 32 * 64> clut_slot_gen_{};

    std::array<PalLutEntry, 256> pal4_lut_{};
    std::uint16_t pal4_lut_gen_{1};
    bool prepared_for_current_frame_{false};

    std::array<Pal4Cand, 256> pal4_cands_{};
    std::array<Pal8Cand, 16> pal8_cands_{};
    std::array<int, 256> pal4_cand_bank_{};
    std::array<int, 16> pal8_cand_bank_{};
    int pal4_cand_count_{0};
    int pal8_cand_count_{0};
    int frame_pal4_count_{0};
    int frame_pal8_count_{0};
    int frame_pal4_overflow_{0};
    int frame_pal8_overflow_{0};
    bool render_idle_{true};
    std::array<Pal4CacheEntry, 64> pal4_cache_{};
    std::array<PalCacheEntry, 4> pal8_cache_{};

    RenderViewport viewport_{};
    std::vector<DrawCmd> op_cmds_;
    std::vector<DrawCmd> pt_cmds_;
    std::vector<DrawCmd> tr_cmds_;
    std::vector<DrawCmd> saved_op_;
    std::vector<DrawCmd> saved_pt_;
    std::vector<DrawCmd> saved_tr_;
    std::uint16_t draw_order_{0};

    std::uint32_t frame_count_{0};
    std::uint32_t last_log_vb_{0};
    std::uint64_t last_log_us_{0};
    std::uint32_t frame_uploads_{0};
    std::uint32_t accum_uploads_{0};
    pvr_ptr_t rgb565_overlay_vram_{nullptr};
    bool backdrop_active_{false};
    bool saved_backdrop_active_{false};
    int backdrop_w_{0};
    int backdrop_h_{0};

    pvr_ptr_t loading_card_vram_{nullptr};
    pvr_ptr_t pause_banner_vram_{nullptr};
    pvr_ptr_t pause_backdrop_vram_{nullptr};
    unsigned pause_backdrop_brightness_{128};
    unsigned pause_overlay_alpha_{0};
    unsigned pause_overlay_brightness_{255};
    bool loading_card_uploaded_{false};
    bool loading_card_active_{false};
    int loading_card_x_{0};
    int loading_card_y_{0};
    int loading_card_w_{0};
    int loading_card_h_{0};

    pvr_ptr_t hud_font_vram_{nullptr};
    pvr_poly_hdr_t hdr_hud_font_{};
    std::uint64_t hud_last_us_{0};
    std::uint32_t hud_frames_{0};
    std::uint32_t hud_argb_{0xFFFFFFFFu};
    char hud_text_[32]{};
};

} // namespace

std::unique_ptr<RendererBackend> create_pvr_renderer() {
    return std::make_unique<DreamcastPvrRenderer>();
}

} // namespace gex::dc
