#include "../sdl2/input.h"
#include "video_layout.h"
#include "gex/game/settings.h"
#include "gex/engine/render_api.h"

#include <gccore.h>

#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <memory>

namespace {

constexpr unsigned fifo_size = 256 * 1024;
constexpr int texture_width = 640, texture_height = 480;

class WiiVideoWindow final : public gex::VideoWindow {
  public:
    bool init() {
#ifdef GEX_GAMECUBE
        switch (SYS_GetVideoMode()) {
        case SYS_VIDEO_PAL:
            render_mode = TVEurgb60Hz240Ds;
            break;
        case SYS_VIDEO_MPAL:
            render_mode = TVMpal240Ds;
            break;
        default:
            render_mode = TVNtsc240Ds;
            break;
        }
#else
        switch (CONF_GetVideo()) {
        case CONF_VIDEO_PAL:
            render_mode = TVEurgb60Hz240Ds;
            break;
        case CONF_VIDEO_MPAL:
            render_mode = TVMpal240Ds;
            break;
        default:
            render_mode = TVNtsc240Ds;
            break;
        }
#endif
        mode = &render_mode;
        for (auto &buffer : buffers) {
            buffer = SYS_AllocateFramebuffer(mode);
            if (!buffer)
                return false;
            // GX owns these buffers; dirty allocator cache lines must not overwrite its output.
            DCInvalidateRange(buffer, VIDEO_GetFrameBufferSize(mode));
            VIDEO_ClearFrameBuffer(mode, MEM_K0_TO_K1(buffer), COLOR_BLACK);
        }
        fifo = memalign(32, fifo_size);
        pixels = static_cast<std::uint16_t *>(memalign(32, texture_width * texture_height * 2));
        if (!fifo || !pixels)
            return false;
        std::memset(fifo, 0, fifo_size);
        GX_Init(fifo, fifo_size);
        initialized = true;
        GX_SetCopyClear({0, 0, 0, 255}, 0x00ffffff);
        GX_SetViewport(0, 0, mode->fbWidth, mode->efbHeight, 0, 1);
        GX_SetScissor(0, 0, mode->fbWidth, mode->efbHeight);
        GX_SetDispCopyYScale(GX_GetYScaleFactor(mode->efbHeight, mode->xfbHeight));
        GX_SetDispCopySrc(0, 0, mode->fbWidth, mode->efbHeight);
        GX_SetDispCopyDst(mode->fbWidth, mode->xfbHeight);
        GX_SetCopyFilter(mode->aa, mode->sample_pattern, GX_FALSE, mode->vfilter);
        GX_SetFieldMode(mode->field_rendering, mode->viHeight == 2 * mode->xfbHeight);
        GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
        GX_SetCullMode(GX_CULL_NONE);
        GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
        GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
        GX_SetColorUpdate(GX_TRUE);
        GX_SetAlphaUpdate(GX_FALSE);
        Mtx44 projection;
        guOrtho(projection, 0, 1, 0, 1, 0, 1);
        GX_LoadProjectionMtx(projection, GX_ORTHOGRAPHIC);
        Mtx model;
        guMtxIdentity(model);
        GX_LoadPosMtxImm(model, GX_PNMTX0);
        GX_SetCurrentMtx(GX_PNMTX0);
        GX_ClearVtxDesc();
        GX_SetVtxDesc(GX_VA_POS, GX_DIRECT);
        GX_SetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
        GX_SetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
        GX_SetNumChans(0);
        GX_SetNumTexGens(1);
        GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
        GX_SetNumTevStages(1);
        GX_SetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLORNULL);
        GX_SetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        VIDEO_Configure(mode);
        VIDEO_SetNextFramebuffer(MEM_K0_TO_K1(buffers[0]));
        VIDEO_SetBlack(false);
        VIDEO_Flush();
        VIDEO_WaitVSync();
        if (mode->viTVMode & VI_NON_INTERLACE)
            VIDEO_WaitVSync();
        return true;
    }

    ~WiiVideoWindow() override {
        if (initialized) {
            GX_DrawDone();
            GX_AbortFrame();
            for (auto buffer : buffers)
                VIDEO_ClearFrameBuffer(mode, MEM_K0_TO_K1(buffer), COLOR_BLACK);
            // Scan out a complete black frame before the loader can reuse our buffers.
            VIDEO_WaitVSync();
            VIDEO_WaitVSync();
            VIDEO_SetBlack(true);
            VIDEO_Flush();
            VIDEO_WaitVSync();
        }
        for (auto buffer : buffers)
            std::free(buffer);
        std::free(pixels);
        std::free(fifo);
    }

    bool pump() override {
        auto *input = static_cast<gex::SdlInputBackend *>(gex::active_input_backend());
        return (!input || input->pump()) && SYS_MainLoop();
    }

    bool gamepad_skip_pressed() override {
        auto *input = static_cast<gex::SdlInputBackend *>(gex::active_input_backend());
        return input && input->skip_pressed();
    }

    bool present(gex::FrameView frame) override {
        if (!frame.pixels || frame.pitch < frame.width)
            return false;
        return upload(
            frame.width, height,
            [&](int x, int y) {
                const unsigned p = frame.pixels[y * frame.pitch + x];
                const unsigned green = (p >> 5) & 31;
                return ((p & 31) << 11) | (green << 6) | ((green >> 4) << 5) | ((p >> 10) & 31);
            },
            true);
    }

    bool present_rgb(gex::RgbFrameView frame) override {
        if (!frame.pixels || frame.pitch_bytes < frame.width * 4 || frame.pitch_bytes % 4)
            return false;
        return upload(frame.width, frame.height, [&](int x, int y) {
            const auto p = frame.pixels[y * (frame.pitch_bytes / 4) + x];
            return ((p >> 8) & 0xf800) | ((p >> 5) & 0x7e0) | ((p >> 3) & 31);
        });
    }

    void set_aspect_ratio(int aspect) override {
#ifdef GEX_GAMECUBE
        display_wide = aspect == GEX_ASPECT_16_9;
#else
        display_wide = CONF_GetAspectRatio() == CONF_ASPECT_16_9;
#endif
        const bool content_wide = aspect == GEX_ASPECT_16_9 || (aspect == GEX_ASPECT_DISPLAY && display_wide);
        gex_renderer_set_viewport_width(content_wide ? 398 : 320);
        viewport = {};
        if (display_wide && !content_wide) {
            viewport.left = 0.125f;
            viewport.right = 0.875f;
        } else if (!display_wide && content_wide) {
            viewport.top = 0.125f;
            viewport.bottom = 0.875f;
        }
    }

  private:
    template <typename Pixel> bool upload(int width, int height, Pixel pixel, bool integer_scale = false) {
        if (width <= 0 || width > texture_width || height <= 0 || height > texture_height)
            return false;
        GX_DrawDone();
        const int tw = (width + 3) & ~3, th = (height + 3) & ~3;
        auto *out = pixels;
        for (int ty = 0; ty < th; ty += 4)
            for (int tx = 0; tx < tw; tx += 4)
                for (int y = 0; y < 4; ++y)
                    for (int x = 0; x < 4; ++x)
                        *out++ = tx + x < width && ty + y < height ? pixel(tx + x, ty + y) : 0;
        DCFlushRange(pixels, tw * th * 2);
        GX_InvalidateTexAll();
        GXTexObj texture;
        GX_InitTexObj(&texture, pixels, tw, th, GX_TF_RGB565, GX_CLAMP, GX_CLAMP, GX_FALSE);
        GX_InitTexObjLOD(&texture, GX_NEAR, GX_NEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
        GX_LoadTexObj(&texture, GX_TEXMAP0);
        const float u = static_cast<float>(width) / tw, v = static_cast<float>(height) / th;
        const auto fitted = integer_scale
                                ? gex::wii::integer_viewport(width, height, mode->fbWidth, mode->efbHeight,
                                                             display_wide, viewport, mode->viHeight / mode->efbHeight)
                                : gex::wii::movie_viewport(width, height, display_wide);
        GX_Begin(GX_QUADS, GX_VTXFMT0, 4);
        GX_Position3f32(fitted.left, fitted.top, 0);
        GX_TexCoord2f32(0, 0);
        GX_Position3f32(fitted.right, fitted.top, 0);
        GX_TexCoord2f32(u, 0);
        GX_Position3f32(fitted.right, fitted.bottom, 0);
        GX_TexCoord2f32(u, v);
        GX_Position3f32(fitted.left, fitted.bottom, 0);
        GX_TexCoord2f32(0, v);
        GX_End();
        GX_DrawDone();
        current ^= 1;
        GX_CopyDisp(buffers[current], GX_TRUE);
        GX_DrawDone();
        VIDEO_SetNextFramebuffer(MEM_K0_TO_K1(buffers[current]));
        VIDEO_Flush();
        VIDEO_WaitVSync();
        return true;
    }

    GXRModeObj render_mode{}, *mode{};
    void *buffers[2]{}, *fifo{};
    std::uint16_t *pixels{};
    unsigned current{};
    bool initialized{}, display_wide{};
    gex::wii::VideoViewport viewport;
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    auto window = std::make_unique<WiiVideoWindow>();
    return window->init() ? std::move(window) : nullptr;
}

extern "C" bool gex_platform_show_error_dialog(int, const char *) {
    return false;
}
