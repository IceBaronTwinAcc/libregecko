#pragma once

#include "gex/platform/renderer.h"
#include "gex/platform/video.h"
#include "gex/platform/graphics_api.h"

#include <memory>
#include <functional>
#include <vector>

struct SDL_Window;

namespace gex {

class BgfxRenderer : public RendererBackend {
  public:
    struct OverlayFrame {
        struct Region {
            int x, y, width, height;
        };
        const std::uint32_t *pixels{};
        // Zero always uploads; a nonzero revision identifies unchanged pixels at the requested size.
        std::uint64_t revision{};
        // Partial updates are valid only against this exact previously uploaded revision.
        std::uint64_t previous_revision{};
        std::vector<Region> dirty{};
    };

    // Android callers must enable SDL_HINT_VIDEO_EXTERNAL_CONTEXT before creating the window.
    static std::unique_ptr<BgfxRenderer> create(SDL_Window *window, GraphicsApi api = GraphicsApi::automatic);
    static const std::vector<GraphicsApi> &supported_apis();
    virtual GraphicsApi graphics_api() const = 0;
    virtual bool present_frame(FrameView frame) = 0;
    virtual bool present_rgb(RgbFrameView frame) = 0;
    virtual bool repaint() = 0;
    virtual void suspend() = 0;
    virtual bool resume() = 0;
    virtual void set_overlay_painter(std::function<OverlayFrame(int, int)> painter) = 0;
    virtual void configure(int scaling, int upscale, int fit, int vsync, int deband) = 0;
    virtual void resize(int width, int height) = 0;
    virtual bool read_pixels(std::vector<std::uint32_t> &pixels, int &width, int &height) = 0;
    // Test-only capture of the complete presentation at the requested output size.
    virtual bool read_presented_pixels(std::vector<std::uint32_t> &pixels, int width, int height) = 0;
};

} // namespace gex
