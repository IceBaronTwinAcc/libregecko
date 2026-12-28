#pragma once

#include "gex/engine/vram_uploads.h"

#include <cstdint>

namespace gex {

struct SolidRectDraw {
    int16_t x, y, width, height;
    uint8_t red, green, blue;
    uint8_t blend_mode;
    bool semi_transparent;
    uint8_t opacity{255};
};

struct SpriteDraw {
    int16_t x, y, width, height;
    uint8_t u, v;
    uint16_t tpage, clut;
    uint8_t red, green, blue;
    uint8_t blend_mode;
    bool semi_transparent, textured;
    int16_t step_dx{0}, step_dy{0};
};

struct TexturedQuadDraw {
    int16_t x[4], y[4];
    uint16_t u[4], v[4];
    uint16_t tpage, clut;
    uint8_t red, green, blue;
    uint8_t blend_mode;
    bool semi_transparent;
    int16_t step_dx{0}, step_dy{0};
    uint8_t opacity{255};
    // Direct hardware quads use texel-edge UVs, unlike legacy packed quad packets.
    bool continuous_uv{false};
};

struct RenderViewport {
    int framebuffer_width{320};
    int framebuffer_height{224};
    int clip_left{0};
    int clip_right{320};
    bool freeze_frame{false};
};

class RendererBackend {
  public:
    virtual ~RendererBackend() = default;

    // Pixels are tightly packed 16-bit VRAM words and may be unaligned.
    // Consume or copy them before returning.
    virtual bool upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding) = 0;
    // Called when the engine resets its VRAM/texture cache (e.g. DRAW_Init / level transitions).
    virtual void reset_vram() {}
    // Links are word offsets in the draw arena (see tile_packet_links.h).
    // Consume or copy the chain before returning; the engine can reuse it.
    virtual void submit_packet_chain(int first_link) = 0;
    virtual void submit_packet_chain_full_step(int first_link) {
        submit_packet_chain(first_link);
    }
    virtual void set_viewport(const RenderViewport &) {}
    virtual int present() = 0; // Nonzero when a frame was presented.
    // Called on pause and after a successful, unfrozen presentation.
    virtual void clear_framebuffer() {}

    // Keep this choice stable while the backend is bound.

    virtual bool uses_direct_submission() const {
        return false;
    }
    // Monitor VSync alone does not enforce the game's fixed simulation cadence.
    virtual bool paces_game_ticks() const {
        return false;
    }
    // Replace any unpresented draws from the previous engine frame.
    virtual void begin_frame() {}
    // Copy these transient records and execute them in order at present(), after deferred uploads.
    virtual void draw_solid_rect(const SolidRectDraw &) {}
    virtual void draw_sprite(const SpriteDraw &) {}
    virtual void draw_textured_quad(const TexturedQuadDraw &) {}
    // Optional 60 Hz midpoint presentation for direct-submission backends (does not discard current draws).
    virtual int present_half_step() { return 0; }
    // Accept a deadline only when preparation can run before the final presentation wait.
    virtual bool set_half_step_deadline(std::uint32_t) { return false; }
    virtual bool set_full_step_deadline(std::uint32_t) { return false; }
    // Optional 320x240 24-bit RGB (0x00RRGGBB) backdrop drawn behind normal UI/sprite primitives in present().
    virtual void draw_rgb32_backdrop(const uint32_t * /*pixels*/, int /*width*/, int /*height*/, bool /*upload*/) {}
    virtual void clear_rgb32_backdrop() {}
    virtual void capture_pause_backdrop() {}
    // Scale the backdrop brightness and blend the pause frame (at overlay_brightness) over the UI, all on 0..256.
    virtual void restore_pause_backdrop(unsigned /*brightness*/, unsigned /*overlay_alpha*/,
                                        unsigned /*overlay_brightness*/) {}
    virtual void release_pause_backdrop() {}
    // Optional standalone ARGB1555 card (e.g. "Loading...") presented over solid black, bypassing PS1 VRAM and freeze_frame.
    virtual void draw_rgb555_card(const uint16_t * /*argb1555*/, int /*width*/, int /*height*/, int /*dst_x*/,
                                  int /*dst_y*/) {}
};

namespace detail {
// The standalone engine probes link renderer operations without gex_platform.
inline RendererBackend *&renderer_slot() {
    static RendererBackend *renderer = nullptr;
    return renderer;
}
inline bool &direct_frame_open() {
    static bool open = false;
    return open;
}

inline void begin_direct_frame(RendererBackend &renderer) {
    if (!direct_frame_open()) {
        direct_frame_open() = true;
        renderer.begin_frame();
    }
}
inline void end_direct_frame() {
    direct_frame_open() = false;
}
} // namespace detail

// The caller owns the backend. Bind on the render thread; nullptr restores the configured fallback, if any.
inline void bind_renderer(RendererBackend *renderer) {
    detail::renderer_slot() = renderer;
    detail::end_direct_frame();
}

inline RendererBackend *active_renderer() {
    return detail::renderer_slot();
}

namespace detail {
inline RendererBackend *direct_renderer_for_draw() {
    auto *renderer = active_renderer();
    if (!renderer || (!direct_frame_open() && !renderer->uses_direct_submission()))
        return nullptr;
    begin_direct_frame(*renderer);
    return renderer;
}
} // namespace detail

} // namespace gex

extern "C" {
bool gex_renderer_upload_vram(Rect16 rect, const void *pixels, VramPixelEncoding encoding);
void gex_renderer_reset_vram(void);
void gex_renderer_submit_packets(int first_link);
void gex_renderer_submit_packets_full_step(int first_link);
int gex_renderer_present(void);
int gex_renderer_present_half_step(void);
void gex_renderer_draw_rgb32_backdrop(const uint32_t *pixels, int width, int height, bool upload);
void gex_renderer_clear_rgb32_backdrop(void);
void gex_renderer_draw_rgb555_card(const uint16_t *argb1555, int width, int height, int dst_x, int dst_y);
bool gex_renderer_last_present_ok(void);
void gex_renderer_capture_pause_backdrop(void);
void gex_renderer_restore_pause_backdrop(unsigned brightness, unsigned overlay_alpha, unsigned overlay_brightness);
void gex_renderer_release_pause_backdrop(void);
void gex_renderer_clear_framebuffer(void);

inline bool gex_renderer_uses_direct_submission(void) {
    const auto *renderer = gex::active_renderer();
    return renderer && renderer->uses_direct_submission();
}

inline bool gex_renderer_paces_game_ticks(void) {
    const auto *renderer = gex::active_renderer();
    return renderer && renderer->paces_game_ticks();
}

inline void gex_renderer_begin_frame(void) {
    if (auto *renderer = gex::active_renderer())
        if (renderer->uses_direct_submission())
            gex::detail::begin_direct_frame(*renderer);
}

inline void gex_renderer_draw_solid_rect(const gex::SolidRectDraw *rect) {
    if (auto *renderer = gex::detail::direct_renderer_for_draw())
        renderer->draw_solid_rect(*rect);
}

inline void gex_renderer_draw_sprite(const gex::SpriteDraw *sprite) {
    if (auto *renderer = gex::detail::direct_renderer_for_draw())
        renderer->draw_sprite(*sprite);
}

inline void gex_renderer_draw_textured_quad(const gex::TexturedQuadDraw *quad) {
    if (auto *renderer = gex::detail::direct_renderer_for_draw())
        renderer->draw_textured_quad(*quad);
}
}
