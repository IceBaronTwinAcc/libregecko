#include "gex/platform/video.h"
#include "gex/engine/perf_overlay.h"
#include "gex/engine/render_api.h"
#include "gex/game/settings.h"
#include "gex/platform/pixel_scaler.h"
#include "gex/platform/timer.h"
#include "input.h"
#include "touch_overlay.h"
#include "../pcm_output.h"
#ifdef GEX_RENDERER_BGFX
#include "../bgfx/renderer.h"
#endif
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(GEX_WIIU) && !defined(GEX_UWP)
#include "app_icon_data.h"
#endif
#ifdef __ANDROID__
#include "../android/touch_input.h"
#endif
#ifdef GEX_UWP
#include "../uwp/uwp_runtime.h"
#endif
#ifdef __EMSCRIPTEN__
#include "gex/engine/sound_worker.h"
#include <emscripten/emscripten.h>
#endif

#include <SDL.h>

#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

extern "C" int gCelDrawInHalfStep;

namespace {

#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(GEX_WIIU) && !defined(GEX_UWP)
void apply_window_icon(SDL_Window *window) {
    constexpr int size = gex::sdl::kAppIconSize;
    constexpr std::size_t total_pixels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    std::vector<std::uint8_t> rgba(total_pixels * 4u, 0);
    std::size_t src = 0;
    std::size_t dst_pixel = 0;
    const std::size_t rle_size = sizeof(gex::sdl::kAppIconRle);
    while (src < rle_size && dst_pixel < total_pixels) {
        const std::uint8_t ctrl = gex::sdl::kAppIconRle[src++];
        if (ctrl >= 128u) {
            const std::size_t run = static_cast<std::size_t>(ctrl - 127u);
            if (src + 4u > rle_size)
                break;
            const std::uint8_t *px = &gex::sdl::kAppIconRle[src];
            src += 4u;
            for (std::size_t k = 0; k < run && dst_pixel < total_pixels; ++k, ++dst_pixel)
                std::memcpy(&rgba[dst_pixel * 4u], px, 4u);
        } else {
            const std::size_t count = static_cast<std::size_t>(ctrl) + 1u;
            for (std::size_t k = 0; k < count && dst_pixel < total_pixels && src + 4u <= rle_size; ++k, ++dst_pixel) {
                std::memcpy(&rgba[dst_pixel * 4u], &gex::sdl::kAppIconRle[src], 4u);
                src += 4u;
            }
        }
    }
    SDL_Surface *surface =
        SDL_CreateRGBSurfaceWithFormatFrom(rgba.data(), size, size, 32, size * 4, SDL_PIXELFORMAT_RGBA32);
    if (surface) {
        SDL_SetWindowIcon(window, surface);
        SDL_FreeSurface(surface);
    }
}
#endif

class SdlWindow final : public gex::VideoWindow {
  public:
    ~SdlWindow() override {
#if defined(GEX_UWP) || defined(__ANDROID__)
        SDL_DelEventWatch(watch_app_events, this);
#endif
#ifdef GEX_RENDERER_BGFX
        bgfx.reset();
        gex::sdl::touch_overlay().release_textures();
        if (overlay_renderer)
            SDL_DestroyRenderer(overlay_renderer);
        if (overlay_surface)
            SDL_FreeSurface(overlay_surface);
#endif
        if (sharp_target)
            SDL_DestroyTexture(sharp_target);
        if (rgb_texture)
            SDL_DestroyTexture(rgb_texture);
        if (texture)
            SDL_DestroyTexture(texture);
        gex::sdl::touch_overlay().release_textures();
        if (renderer)
            SDL_DestroyRenderer(renderer);
        if (window)
            SDL_DestroyWindow(window);
#if defined(__ANDROID__) && defined(GEX_RENDERER_BGFX)
        SDL_ResetHint(SDL_HINT_VIDEO_EXTERNAL_CONTEXT);
#endif
        if (video_initialized) {
            SDL_ShowCursor(SDL_ENABLE);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    bool open() {
        const GexSettings *settings = gex_settings_get();
#ifdef GEX_RENDERER_BGFX
        const auto requested_api = static_cast<gex::GraphicsApi>(settings->renderer_api);
#endif
        output_mode = settings ? settings->output_mode : GEX_OUTPUT_FULLSCREEN_WINDOW;
        scaling_filter = settings ? settings->scaling_filter : GEX_SCALING_NEAREST;
        upscale_filter = settings ? settings->upscale_filter : GEX_UPSCALE_NONE;
        image_fit = settings ? settings->image_fit : GEX_IMAGE_FIT_FIT;
        vsync = settings ? (settings->vsync ? 1 : 0) : 1;
        deband = settings ? (settings->deband ? 1 : 0) : 0;
        windowed_scale = settings ? settings->windowed_scale : 3;
        if (windowed_scale < 1)
            windowed_scale = 1;
        else if (windowed_scale > 16)
            windowed_scale = 16;
        const int aspect_ratio = settings ? settings->aspect_ratio : GEX_ASPECT_DISPLAY;

        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, scaling_filter == GEX_SCALING_BILINEAR ? "1" : "0");
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
            std::fprintf(stderr, "GEX SDL2 video initialization failed: %s\n", SDL_GetError());
            return false;
        }
        video_initialized = true;

        const int init_logical_w = (aspect_ratio == GEX_ASPECT_16_9) ? 398 : width;
        Uint32 window_flags = SDL_WINDOW_RESIZABLE;
#if defined(__ANDROID__)
#ifdef GEX_RENDERER_BGFX
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_EXTERNAL_CONTEXT,
                                requested_api == gex::GraphicsApi::software ? "0" : "1", SDL_HINT_OVERRIDE);
#endif
        (void)init_logical_w;
        SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
        SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
        window_flags = SDL_WINDOW_FULLSCREEN;
        window = SDL_CreateWindow("Gex", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 0, 0, window_flags);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        fullscreen = true;
#elif defined(GEX_WIIU) || defined(GEX_UWP)
        (void)init_logical_w;
        (void)window_flags;
        window = SDL_CreateWindow("Gex", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 0, 0, SDL_WINDOW_FULLSCREEN);
        if (!window)
            return false;
        fullscreen = true;
#elif defined(__EMSCRIPTEN__)
        window = SDL_CreateWindow("Gex", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, init_logical_w * 2,
                                  height * 2, window_flags);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        fullscreen = false;
#else
        if (output_mode == GEX_OUTPUT_FULLSCREEN_WINDOW)
            window_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

        window = SDL_CreateWindow("Gex", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                  init_logical_w * windowed_scale, height * windowed_scale, window_flags);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        apply_window_icon(window);
        if (output_mode == GEX_OUTPUT_EXCLUSIVE_FULLSCREEN) {
            apply_native_exclusive_display_mode();
            if (SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN) != 0)
                SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
        fullscreen = (output_mode != GEX_OUTPUT_WINDOWED);
        SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
#endif

#ifdef GEX_RENDERER_BGFX
        if (requested_api != gex::GraphicsApi::software)
            bgfx = gex::BgfxRenderer::create(window, requested_api);
        if (bgfx) {
            configure_bgfx();
            bgfx->set_overlay_painter([this](int w, int h) { return paint_bgfx_overlay(w, h); });
            gex::bind_renderer(bgfx.get());
        }
        if (!bgfx) {
#ifdef __ANDROID__
            SDL_SetHintWithPriority(SDL_HINT_VIDEO_EXTERNAL_CONTEXT, "0", SDL_HINT_OVERRIDE);
#endif
#endif
            const Uint32 renderer_flags = SDL_RENDERER_ACCELERATED | (vsync ? SDL_RENDERER_PRESENTVSYNC : 0u);
            renderer = SDL_CreateRenderer(window, -1, renderer_flags);
            if (!renderer)
                renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
            if (!renderer) {
                std::fprintf(stderr, "GEX SDL2 renderer creation failed: %s\n", SDL_GetError());
                return false;
            }

            SDL_RendererInfo rinfo{};
            if (SDL_GetRendererInfo(renderer, &rinfo) == 0)
                supports_render_target = (rinfo.flags & SDL_RENDERER_TARGETTEXTURE) != 0;

            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
#ifdef GEX_RENDERER_BGFX
        }
#endif
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        if (!sync_viewport())
            return false;

        input.init();
#if !defined(GEX_WIIU) && !defined(GEX_UWP)
        gex::sdl::touch_overlay().init();
#endif
        gex_settings_apply_controls();
#ifdef __ANDROID__
        gex::android::init_input();
        sync_refresh_rate();
#elif !defined(GEX_WIIU) && !defined(GEX_UWP)
        SDL_StartTextInput();
#endif
#ifdef GEX_UWP
        keyboard().focus((SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0);
#endif
#if defined(GEX_UWP) || defined(__ANDROID__)
        SDL_AddEventWatch(watch_app_events, this);
#endif
        return true;
    }

    gex::InputFrame read_actions(bool sample_primary) override {
        gex::InputFrame frame = gex::VideoWindow::read_actions(sample_primary);
#if !defined(GEX_WIIU) && !defined(GEX_UWP)
        gex::sdl::touch_overlay().merge_input(sample_primary, frame);
#endif
#ifdef __ANDROID__
        if (gex::android::consume_back_trigger())
            frame.character = 0x1b;
#endif
        input.merge(sample_primary, frame);
        return frame;
    }

    bool gamepad_skip_pressed() override {
        return input.skip_pressed();
    }

    bool wait_for_input(std::uint32_t milliseconds) override {
#ifdef __EMSCRIPTEN__
        gex_sleep(milliseconds < 8 ? milliseconds : 8);
#else
        SDL_WaitEventTimeout(nullptr, static_cast<int>(milliseconds));
#endif
        return true;
    }

    bool pump() override {
#ifdef GEX_UWP
        if (gex::uwp::window_closed())
            return false;
#endif
        pcm_poll_idle();
#ifdef __ANDROID__
        sync_refresh_rate();
#endif
#ifdef __EMSCRIPTEN__
        gex_pump_sound_worker();
#endif
        auto &touch = gex::sdl::touch_overlay();
        const bool was_editing = touch.editing();
        int winW = 0, winH = 0, outW = 0, outH = 0;
        if (window)
            SDL_GetWindowSize(window, &winW, &winH);
        if (!renderer || SDL_GetRendererOutputSize(renderer, &outW, &outH) != 0) {
            outW = winW;
            outH = winH;
        }
        bool need_repaint = false;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_RENDER_TARGETS_RESET) {
                sharp_dirty = true;
                continue;
            }
            if (event.type == SDL_RENDER_DEVICE_RESET) {
#ifdef GEX_RENDERER_BGFX
                if (bgfx)
                    continue;
#endif
                SDL_DestroyTexture(sharp_target);
                SDL_DestroyTexture(rgb_texture);
                SDL_DestroyTexture(texture);
                sharp_target = rgb_texture = texture = nullptr;
                sharp_dirty = game_texture_dirty = true;
                has_frame = false;
                touch.release_textures();
                continue;
            }
            if (event.type == SDL_QUIT)
                return false;
#if !defined(GEX_WIIU) && !defined(GEX_UWP)
            if (touch.handle_event(event, winW, winH, outW, outH)) {
                need_repaint = true;
                continue;
            }
#endif
            if (input.handle_controller_event(event)) {
                if (event.type == SDL_CONTROLLERDEVICEADDED || event.type == SDL_CONTROLLERDEVICEREMOVED) {
                    touch.refresh_device_state();
                    need_repaint = true;
                } else if (event.type == SDL_CONTROLLERBUTTONDOWN ||
                           (event.type == SDL_CONTROLLERAXISMOTION &&
                            (event.caxis.value > 12000 || event.caxis.value < -12000))) {
                    touch.notify_non_touch_input();
                }
                continue;
            }
            if (event.type == SDL_JOYDEVICEADDED || event.type == SDL_JOYDEVICEREMOVED) {
                touch.refresh_device_state();
                need_repaint = true;
                continue;
            }
#if defined(__ANDROID__) || defined(GEX_WIIU) || defined(GEX_UWP)
            if (event.type == SDL_APP_WILLENTERBACKGROUND) {
                input.handle_app_event(event);
                touch.release_all_inputs();
                continue;
            }
            if (event.type == SDL_APP_DIDENTERFOREGROUND) {
                input.handle_app_event(event);
                sync_viewport();
#ifdef GEX_RENDERER_BGFX
                if (bgfx && !bgfx->resume())
                    return false;
#endif
                if (has_frame)
                    paint();
                continue;
            }
#endif
            if (event.type == SDL_WINDOWEVENT) {
                switch (event.window.event) {
                case SDL_WINDOWEVENT_CLOSE:
                    return false;
                case SDL_WINDOWEVENT_FOCUS_GAINED:
                    keyboard().focus(true);
                    touch.refresh_device_state();
                    break;
                case SDL_WINDOWEVENT_FOCUS_LOST:
                    keyboard().focus(false);
                    touch.release_all_inputs();
                    break;
                case SDL_WINDOWEVENT_EXPOSED:
                    if (has_frame)
                        paint();
                    break;
                case SDL_WINDOWEVENT_RESIZED:
                case SDL_WINDOWEVENT_SIZE_CHANGED: {
                    const int prev_width = logical_width;
                    sync_viewport();
                    if (has_frame && logical_width == prev_width)
                        paint();
                    break;
                }
                default:
                    break;
                }
            } else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                const bool down = event.type == SDL_KEYDOWN;
                if (down)
                    touch.notify_non_touch_input();
                if (down && event.key.keysym.sym == SDLK_F11 && event.key.repeat == 0) {
                    toggle_fullscreen();
                    continue;
                }
                input.handle_event(event);
            } else if (event.type == SDL_TEXTINPUT) {
                input.handle_event(event);
            }
        }
        const bool is_editing = touch.editing();
#if !defined(__ANDROID__) && !defined(__EMSCRIPTEN__) && !defined(GEX_WIIU) && !defined(GEX_UWP)
        if (is_editing != was_editing) {
            SDL_ShowCursor((is_editing || !fullscreen) ? SDL_ENABLE : SDL_DISABLE);
        }
#else
        (void)was_editing;
        (void)is_editing;
#endif
        if (need_repaint && has_frame)
            paint();
        return window != nullptr;
    }

    bool present(gex::FrameView frame) override {
#ifdef GEX_RENDERER_BGFX
        if (bgfx) {
            has_frame = bgfx->present_frame(frame);
            return has_frame;
        }
#endif
        if (!window || !renderer)
            return false;
        const int frameWidth = frame.width > 0 ? frame.width : width;
        if (!ensure_texture(frameWidth))
            return false;
        if (presenting_rgb)
            sharp_dirty = true;
        presenting_rgb = false;
        bool changed = game_texture_dirty;
        for (int y = 0; y < height; ++y) {
            std::uint32_t *dst = pixels.data() + y * frameWidth;
            const std::uint16_t *src = frame.pixels + y * frame.pitch;
            for (int x = 0; x < frameWidth; ++x)
                if (const auto pixel = 0xff000000u | gex::frame_rgb(src[x]); dst[x] != pixel) {
                    dst[x] = pixel;
                    changed = true;
                }
        }
        if (changed && !upload_game_pixels())
            return false;
        has_frame = true;
        paint();
        if (pending_aspect_sync && !gCelDrawInHalfStep) {
            pending_aspect_sync = false;
            apply_aspect_ratio_now(pending_aspect_mode);
        }
#ifdef __EMSCRIPTEN__
        gex_pump_sound_worker();
        emscripten_sleep(0);
#endif
        return true;
    }

    bool present_rgb(gex::RgbFrameView frame) override {
#ifdef GEX_RENDERER_BGFX
        if (bgfx) {
            has_frame = bgfx->present_rgb(frame);
            return has_frame;
        }
#endif
        if (!window || !renderer || !frame.pixels || frame.width <= 0 || frame.height <= 0 || frame.pitch_bytes <= 0)
            return false;
        const bool do_deband = frame.apply_upscale && (deband != 0);
        const bool do_upscale = frame.apply_upscale && upscale_filter != GEX_UPSCALE_NONE;
        const int tex_w = do_upscale ? frame.width * 2 : frame.width;
        const int tex_h = do_upscale ? frame.height * 2 : frame.height;
        if (!ensure_rgb_texture(tex_w, tex_h))
            return false;
        rgb_logical_width = frame.width;
        rgb_logical_height = frame.height;
        presenting_rgb = true;
        if (do_deband || do_upscale) {
            const std::uint32_t *src_ptr = frame.pixels;
            const int expected_pitch = frame.width * static_cast<int>(sizeof(std::uint32_t));
            if (frame.pitch_bytes != expected_pitch) {
                rgb_scratch.resize(static_cast<size_t>(frame.width) * static_cast<size_t>(frame.height));
                const auto *base = reinterpret_cast<const std::uint8_t *>(frame.pixels);
                for (int y = 0; y < frame.height; ++y) {
                    std::memcpy(rgb_scratch.data() + static_cast<size_t>(y) * static_cast<size_t>(frame.width),
                                base + static_cast<size_t>(y) * static_cast<size_t>(frame.pitch_bytes),
                                static_cast<size_t>(expected_pitch));
                }
                src_ptr = rgb_scratch.data();
            }
            const auto *original = src_ptr;
            if (do_deband) {
                deband_pixels.resize(static_cast<size_t>(frame.width) * static_cast<size_t>(frame.height));
                gex::deband_frame(src_ptr, frame.width, frame.height, deband_pixels.data());
                src_ptr = deband_pixels.data();
            }
            if (do_upscale) {
                upscaled_pixels.resize(static_cast<size_t>(tex_w) * static_cast<size_t>(tex_h));
                gex::upscale_2x(upscale_filter, src_ptr, frame.width, frame.height, upscaled_pixels.data(), true,
                                original);
                src_ptr = upscaled_pixels.data();
            }
            if (SDL_UpdateTexture(rgb_texture, nullptr, src_ptr, tex_w * static_cast<int>(sizeof(std::uint32_t))) != 0)
                return false;
        } else {
            if (SDL_UpdateTexture(rgb_texture, nullptr, frame.pixels, frame.pitch_bytes) != 0)
                return false;
        }
        has_frame = true;
        sharp_dirty = true;
        paint();
        return true;
    }

  private:
#ifdef GEX_RENDERER_BGFX
    void configure_bgfx() {
        if (bgfx)
            bgfx->configure(scaling_filter, upscale_filter, image_fit, vsync, deband);
    }

    const std::uint32_t *paint_bgfx_overlay(int w, int h) {
        has_frame = true;
        if (pending_aspect_sync && !gCelDrawInHalfStep) {
            pending_aspect_sync = false;
            apply_aspect_ratio_now(pending_aspect_mode);
        }
        auto &touch = gex::sdl::touch_overlay();
        if (!touch.visible() && !touch.editing())
            return nullptr;
        if (!overlay_surface || overlay_surface->w != w || overlay_surface->h != h) {
            touch.release_textures();
            if (overlay_renderer)
                SDL_DestroyRenderer(overlay_renderer);
            if (overlay_surface)
                SDL_FreeSurface(overlay_surface);
            overlay_renderer = nullptr;
            overlay_surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
            if (!overlay_surface)
                return nullptr;
            overlay_renderer = SDL_CreateSoftwareRenderer(overlay_surface);
        }
        if (!overlay_renderer)
            return nullptr;
        SDL_SetRenderDrawColor(overlay_renderer, 0, 0, 0, 0);
        SDL_RenderClear(overlay_renderer);
        touch.render(overlay_renderer, w, h);
        SDL_RenderPresent(overlay_renderer);
        return static_cast<const std::uint32_t *>(overlay_surface->pixels);
    }
#endif
#ifdef __ANDROID__
    void sync_refresh_rate() {
        const int rate = gex_settings_framerate_60() ? 60 : 30;
        if (requested_refresh_rate != rate) {
            requested_refresh_rate = rate;
            gex::android::set_refresh_rate(rate);
        }
    }
#endif

    bool upload_game_pixels() {
        if (!texture || logical_width <= 0)
            return false;
        game_texture_dirty = true;
        sharp_dirty = true;
        const std::uint32_t *src_ptr = pixels.data();
        if (deband != 0) {
            deband_pixels.resize(static_cast<size_t>(logical_width) * static_cast<size_t>(height));
            gex::deband_frame(src_ptr, logical_width, height, deband_pixels.data());
            src_ptr = deband_pixels.data();
        }
        if (upscale_filter != GEX_UPSCALE_NONE) {
            upscaled_pixels.resize(static_cast<size_t>(logical_width * 2) * static_cast<size_t>(height * 2));
            gex::upscale_2x(upscale_filter, src_ptr, logical_width, height, upscaled_pixels.data(), true,
                            pixels.data());
            if (SDL_UpdateTexture(texture, nullptr, upscaled_pixels.data(),
                                  logical_width * 2 * static_cast<int>(sizeof(std::uint32_t))) != 0)
                return false;
        } else if (SDL_UpdateTexture(texture, nullptr, src_ptr,
                                     logical_width * static_cast<int>(sizeof(std::uint32_t))) != 0) {
            return false;
        }
        game_texture_dirty = false;
        return true;
    }

    bool ensure_sharp_target(int targetWidth, int targetHeight) {
        if (sharp_target && sharp_width == targetWidth && sharp_height == targetHeight)
            return true;
        if (sharp_target) {
            SDL_DestroyTexture(sharp_target);
            sharp_target = nullptr;
        }
#ifdef GEX_WIIU
        // GX2 writes RGBA colour buffers; ARGB's sampling swizzle would be applied a second time.
        constexpr Uint32 target_format = SDL_PIXELFORMAT_RGBA8888;
#else
        constexpr Uint32 target_format = SDL_PIXELFORMAT_ARGB8888;
#endif
        sharp_target = SDL_CreateTexture(renderer, target_format, SDL_TEXTUREACCESS_TARGET, targetWidth, targetHeight);
        if (!sharp_target)
            return false;
#if SDL_VERSION_ATLEAST(2, 0, 12)
        SDL_SetTextureScaleMode(sharp_target, SDL_ScaleModeLinear);
#endif
        sharp_width = targetWidth;
        sharp_height = targetHeight;
        sharp_dirty = true;
        return true;
    }

    bool ensure_rgb_texture(int targetWidth, int targetHeight) {
        if (rgb_texture && rgb_width == targetWidth && rgb_height == targetHeight)
            return true;
        if (rgb_texture) {
            SDL_DestroyTexture(rgb_texture);
            rgb_texture = nullptr;
        }
        rgb_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, targetWidth,
                                        targetHeight);
        if (!rgb_texture) {
            std::fprintf(stderr, "GEX SDL2 RGB texture creation failed: %s\n", SDL_GetError());
            return false;
        }
#if SDL_VERSION_ATLEAST(2, 0, 12)
        SDL_SetTextureScaleMode(rgb_texture,
                                scaling_filter == GEX_SCALING_BILINEAR ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
#endif
        rgb_width = targetWidth;
        rgb_height = targetHeight;
        return true;
    }

    bool ensure_texture(int targetLogicalWidth) {
        const int scale = (upscale_filter != GEX_UPSCALE_NONE) ? 2 : 1;
        const int texW = targetLogicalWidth * scale;
        const int texH = height * scale;
        if (texture && logical_width == targetLogicalWidth && texture_width == texW && texture_height == texH)
            return true;
        if (texture) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        }
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, texW, texH);
        if (!texture) {
            std::fprintf(stderr, "GEX SDL2 texture creation failed: %s\n", SDL_GetError());
            return false;
        }
#if SDL_VERSION_ATLEAST(2, 0, 12)
        SDL_SetTextureScaleMode(texture,
                                scaling_filter == GEX_SCALING_BILINEAR ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
#endif
        if (logical_width != targetLogicalWidth) {
            logical_width = targetLogicalWidth;
            pixels.assign(static_cast<size_t>(targetLogicalWidth) * height, 0xff000000u);
        }
        texture_width = texW;
        texture_height = texH;
        game_texture_dirty = true;
        return true;
    }

    bool sync_viewport() {
        int outW = 0, outH = 0;
        if (!renderer || SDL_GetRendererOutputSize(renderer, &outW, &outH) != 0)
            SDL_GetWindowSize(window, &outW, &outH);
        const int targetWidth = gex_renderer_configured_width(outW, outH);
        gex_renderer_set_viewport_width(targetWidth);
#ifdef GEX_RENDERER_BGFX
        if (bgfx) {
            logical_width = targetWidth;
            bgfx->resize(outW, outH);
            return true;
        }
#endif
        if (!ensure_texture(targetWidth))
            return false;
        return true;
    }

    void set_output_mode(int mode) override {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(GEX_WIIU) || defined(GEX_UWP)
        (void)mode;
        return;
#else
        if (mode < GEX_OUTPUT_EXCLUSIVE_FULLSCREEN || mode > GEX_OUTPUT_WINDOWED)
            mode = GEX_OUTPUT_FULLSCREEN_WINDOW;
        if (!window) {
            output_mode = mode;
            return;
        }
        if (output_mode == mode)
            return;
        output_mode = mode;
        fullscreen = (mode != GEX_OUTPUT_WINDOWED);
        Uint32 fs_flag = 0;
        if (mode == GEX_OUTPUT_EXCLUSIVE_FULLSCREEN)
            fs_flag = SDL_WINDOW_FULLSCREEN;
        else if (mode == GEX_OUTPUT_FULLSCREEN_WINDOW)
            fs_flag = SDL_WINDOW_FULLSCREEN_DESKTOP;

        // Switching directly between exclusive and desktop fullscreen can be ignored on some WMs;
        // step through windowed briefly if both old and new are fullscreen modes.
        const Uint32 cur_flags = SDL_GetWindowFlags(window);
        const bool was_fs = (cur_flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) != 0;
        if (was_fs && fs_flag != 0)
            SDL_SetWindowFullscreen(window, 0);
        if (fs_flag == SDL_WINDOW_FULLSCREEN)
            apply_native_exclusive_display_mode();
        if (SDL_SetWindowFullscreen(window, fs_flag) != 0 && fs_flag == SDL_WINDOW_FULLSCREEN)
            SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        if (!fullscreen) {
            const int win_w = (logical_width > 0 ? logical_width : width) * windowed_scale;
            SDL_SetWindowSize(window, win_w, height * windowed_scale);
            SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
        SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
        const int prev_width = logical_width;
        sync_viewport();
        if (has_frame && logical_width == prev_width)
            paint();
#endif
    }

    void apply_aspect_ratio_now(int mode) {
        if (!window)
            return;
        int outW = 0, outH = 0;
        if (!renderer || SDL_GetRendererOutputSize(renderer, &outW, &outH) != 0)
            SDL_GetWindowSize(window, &outW, &outH);
        const int targetWidth = gex_renderer_configured_width(outW, outH);
        gex_renderer_set_viewport_width(targetWidth);
        if (!fullscreen && mode != GEX_ASPECT_DISPLAY && targetWidth > 0) {
            int cur_w = 0, cur_h = 0;
            SDL_GetWindowSize(window, &cur_w, &cur_h);
            const int target_h = cur_h > 0 ? cur_h : height * windowed_scale;
            const int target_w = (target_h * targetWidth + height / 2) / height;
            if (target_w > 0 && target_w != cur_w)
                SDL_SetWindowSize(window, target_w, target_h);
        }
    }

    void set_aspect_ratio(int mode) override {
        if (!window)
            return;
        if (has_frame) {
            pending_aspect_mode = mode;
            pending_aspect_sync = true;
            return;
        }
        apply_aspect_ratio_now(mode);
    }

    void apply_native_exclusive_display_mode() {
        if (!window)
            return;
        int display_index = SDL_GetWindowDisplayIndex(window);
        if (display_index < 0)
            display_index = 0;
        SDL_DisplayMode desktop_mode{};
        if (SDL_GetDesktopDisplayMode(display_index, &desktop_mode) == 0)
            SDL_SetWindowDisplayMode(window, &desktop_mode);
    }

    void set_scaling_filter(int filter) override {
        if (filter < GEX_SCALING_NEAREST || filter > GEX_SCALING_SHARP_BILINEAR)
            filter = GEX_SCALING_NEAREST;
        scaling_filter = filter;
#ifdef GEX_RENDERER_BGFX
        configure_bgfx();
#endif
        sharp_dirty = true;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, scaling_filter == GEX_SCALING_BILINEAR ? "1" : "0");
#if SDL_VERSION_ATLEAST(2, 0, 12)
        const SDL_ScaleMode mode = scaling_filter == GEX_SCALING_BILINEAR ? SDL_ScaleModeLinear : SDL_ScaleModeNearest;
        if (texture)
            SDL_SetTextureScaleMode(texture, mode);
        if (rgb_texture)
            SDL_SetTextureScaleMode(rgb_texture, mode);
#endif
        if (has_frame)
            paint();
    }

    void set_upscale_filter(int filter) override {
        filter = gex_normalize_upscale_filter(filter);
        if (upscale_filter == filter)
            return;
        upscale_filter = filter;
#ifdef GEX_RENDERER_BGFX
        configure_bgfx();
        if (bgfx) {
            if (has_frame)
                paint();
            return;
        }
#endif
        if (renderer && logical_width > 0 && ensure_texture(logical_width) && has_frame && !presenting_rgb) {
            if (upload_game_pixels())
                paint();
        }
    }

    void set_deband(int enabled) override {
        const int next = enabled ? 1 : 0;
        if (deband == next)
            return;
        deband = next;
#ifdef GEX_RENDERER_BGFX
        configure_bgfx();
        if (bgfx) {
            if (has_frame)
                paint();
            return;
        }
#endif
        if (renderer && logical_width > 0 && has_frame && !presenting_rgb) {
            if (upload_game_pixels())
                paint();
        }
    }

    void set_image_fit(int fit) override {
        if (fit < GEX_IMAGE_FIT_FIT || fit > GEX_IMAGE_FIT_INTEGER)
            fit = GEX_IMAGE_FIT_FIT;
        if (image_fit == fit)
            return;
        image_fit = fit;
#ifdef GEX_RENDERER_BGFX
        configure_bgfx();
#endif
        if (has_frame)
            paint();
    }

    void set_vsync(int enabled) override {
        const int next = enabled ? 1 : 0;
        if (vsync == next)
            return;
        vsync = next;
#ifdef GEX_RENDERER_BGFX
        configure_bgfx();
#endif
#if SDL_VERSION_ATLEAST(2, 0, 18)
        if (renderer)
            SDL_RenderSetVSync(renderer, vsync);
#endif
    }

    void set_windowed_scale(int scale) override {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || defined(GEX_WIIU) || defined(GEX_UWP)
        (void)scale;
        return;
#else
        if (scale < 1)
            scale = 1;
        if (scale > 16)
            scale = 16;
        if (windowed_scale == scale)
            return;
        windowed_scale = scale;
        if (window && !fullscreen) {
            const int base_w = logical_width > 0 ? logical_width : width;
            SDL_SetWindowSize(window, base_w * windowed_scale, height * windowed_scale);
            SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            const int prev_width = logical_width;
            sync_viewport();
            if (has_frame && logical_width == prev_width)
                paint();
        }
#endif
    }

    void toggle_fullscreen() {
#if defined(GEX_WIIU) || defined(GEX_UWP)
        return;
#else
        const int next_mode = fullscreen ? GEX_OUTPUT_WINDOWED : GEX_OUTPUT_FULLSCREEN_WINDOW;
        gex_settings_mut()->output_mode = next_mode;
        gex_settings_save();
        set_output_mode(next_mode);
#endif
    }

    void present_renderer() {
        if (vsync) {
            gex::PerfWaitScope wait_scope;
            SDL_RenderPresent(renderer);
        } else {
            SDL_RenderPresent(renderer);
        }
    }

    void present_with_overlay(int outW, int outH) {
#if defined(GEX_WIIU) || defined(GEX_UWP)
        (void)outW;
        (void)outH;
#else
        gex::sdl::touch_overlay().render(renderer, outW, outH);
#endif
        present_renderer();
    }

    void paint() {
#ifdef GEX_RENDERER_BGFX
        if (bgfx) {
            bgfx->repaint();
            return;
        }
#endif
        int outW = 0, outH = 0;
        if (SDL_GetRendererOutputSize(renderer, &outW, &outH) != 0)
            SDL_GetWindowSize(window, &outW, &outH);

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_Texture *active = (presenting_rgb && rgb_texture) ? rgb_texture : texture;
        if (!active) {
            SDL_RenderClear(renderer);
            present_with_overlay(outW, outH);
            return;
        }

        const int src_w = (presenting_rgb && rgb_texture) ? rgb_width : texture_width;
        const int src_h = (presenting_rgb && rgb_texture) ? rgb_height : texture_height;
        const int log_w = (presenting_rgb && rgb_texture) ? (rgb_logical_width > 0 ? rgb_logical_width : rgb_width)
                                                          : (logical_width > 0 ? logical_width : width);
        const int log_h =
            (presenting_rgb && rgb_texture) ? (rgb_logical_height > 0 ? rgb_logical_height : rgb_height) : height;
        const gex::FitRect fit = gex::compute_image_fit_rect(log_w, log_h, outW, outH, image_fit);
        SDL_Rect dst{fit.x, fit.y, fit.w, fit.h};

        if (scaling_filter == GEX_SCALING_SHARP_BILINEAR && src_w > 0 && src_h > 0) {
            const gex::SharpPrescale pre = gex::compute_sharp_bilinear_scale(src_w, src_h, dst.w, dst.h);
            if (supports_render_target && (pre.sx > 1 || pre.sy > 1) &&
                ensure_sharp_target(src_w * pre.sx, src_h * pre.sy)) {
                if (sharp_dirty) {
                    SDL_SetRenderTarget(renderer, sharp_target);
                    SDL_RenderCopy(renderer, active, nullptr, nullptr);
                    SDL_SetRenderTarget(renderer, nullptr);
                    sharp_dirty = false;
                }
                SDL_RenderClear(renderer);
                SDL_RenderCopy(renderer, sharp_target, nullptr, &dst);
                present_with_overlay(outW, outH);
                return;
            }
#if SDL_VERSION_ATLEAST(2, 0, 12)
            SDL_SetTextureScaleMode(active, SDL_ScaleModeLinear);
#endif
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, active, nullptr, &dst);
#if SDL_VERSION_ATLEAST(2, 0, 12)
            SDL_SetTextureScaleMode(active, SDL_ScaleModeNearest);
#endif
            present_with_overlay(outW, outH);
            return;
        }

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, active, nullptr, &dst);
        present_with_overlay(outW, outH);
    }

    SDL_Window *window = nullptr;
#ifdef GEX_RENDERER_BGFX
    std::unique_ptr<gex::BgfxRenderer> bgfx;
    SDL_Surface *overlay_surface = nullptr;
    SDL_Renderer *overlay_renderer = nullptr;
#endif
#if defined(GEX_UWP) || defined(__ANDROID__)
    static int SDLCALL watch_app_events(void *userdata, SDL_Event *event) {
        auto &self = *static_cast<SdlWindow *>(userdata);
        // Release the GPU before SDL blocks polling or Android destroys its native surface.
#ifdef GEX_RENDERER_BGFX
        if (event->type == SDL_APP_WILLENTERBACKGROUND && self.bgfx)
            self.bgfx->suspend();
#endif
        if (self.input.handle_app_event(*event) && !self.keyboard().focused())
            gex::sdl::touch_overlay().release_all_inputs();
        return 1;
    }
#endif
    SDL_Renderer *renderer = nullptr;
    SDL_Texture *texture = nullptr;
    SDL_Texture *rgb_texture = nullptr;
    SDL_Texture *sharp_target = nullptr;
    int logical_width = 0;
    int texture_width = 0;
    int texture_height = 0;
    int sharp_width = 0;
    int sharp_height = 0;
    int rgb_width = 0;
    int rgb_height = 0;
    int rgb_logical_width = 0;
    int rgb_logical_height = 0;
    int output_mode = GEX_OUTPUT_FULLSCREEN_WINDOW;
    int scaling_filter = GEX_SCALING_NEAREST;
    int upscale_filter = GEX_UPSCALE_NONE;
    int deband = 0;
    int image_fit = GEX_IMAGE_FIT_FIT;
    int vsync = 1;
    int windowed_scale = 3;
    bool supports_render_target = false;
    bool game_texture_dirty = true;
    bool sharp_dirty = true;
    bool video_initialized = false;
    gex::SdlInputBackend input{keyboard()};
    bool fullscreen = false;
    bool has_frame = false;
    bool presenting_rgb = false;
    bool pending_aspect_sync = false;
#ifdef __ANDROID__
    int requested_refresh_rate = 0;
#endif
    int pending_aspect_mode = GEX_ASPECT_DISPLAY;
    std::vector<std::uint32_t> pixels;
    std::vector<std::uint32_t> deband_pixels;
    std::vector<std::uint32_t> upscaled_pixels;
    std::vector<std::uint32_t> rgb_scratch;
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    auto window = std::make_unique<SdlWindow>();
    if (window->open())
        return window;
    std::fputs("Could not open an SDL2 window for GEX\n", stderr);
    return nullptr;
}

extern "C" bool gex_platform_show_error_dialog(int, const char *text) {
#ifdef GEX_UWP
    gex::uwp::show_message_dialog(L"Gex", gex::uwp::utf8_to_wide(text ? text : "Unknown error"), false);
    return true;
#else
    (void)text;
    return false;
#endif
}
