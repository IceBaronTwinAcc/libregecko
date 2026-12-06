#include "gex/platform/video.h"
#include "gex/engine/render_api.h"
#include "gex/game/settings.h"
#ifdef __ANDROID__
#include "../android/touch_input.h"
#endif
#ifdef __EMSCRIPTEN__
#include "gex/engine/sound_worker.h"
#include <emscripten/emscripten.h>
#endif

#include <SDL.h>

#include <cstdio>
#include <cstdint>
#include <vector>

extern "C" int gCelDrawInHalfStep;

namespace {

unsigned virtual_key(SDL_Keycode symbol) {
    if (symbol >= SDLK_a && symbol <= SDLK_z)
        return static_cast<unsigned>(symbol - SDLK_a + 'A');
    if (symbol >= SDLK_0 && symbol <= SDLK_9)
        return static_cast<unsigned>(symbol);
    if (symbol >= SDLK_F1 && symbol <= SDLK_F12)
        return static_cast<unsigned>(symbol - SDLK_F1 + 0x70);
    switch (symbol) {
    case SDLK_BACKSPACE:
        return 0x08;
    case SDLK_TAB:
        return 0x09;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return 0x0d;
    case SDLK_LSHIFT:
    case SDLK_RSHIFT:
        return 0x10;
    case SDLK_LCTRL:
    case SDLK_RCTRL:
        return 0x11;
    case SDLK_LALT:
    case SDLK_RALT:
        return 0x12;
    case SDLK_PAUSE:
        return 0x13;
    case SDLK_ESCAPE:
        return 0x1b;
    case SDLK_SPACE:
        return 0x20;
    case SDLK_LEFT:
        return 0x25;
    case SDLK_UP:
        return 0x26;
    case SDLK_RIGHT:
        return 0x27;
    case SDLK_DOWN:
        return 0x28;
    default:
        return 0;
    }
}

class SdlWindow final : public gex::VideoWindow {
  public:
    static constexpr int windowed_scale = 3;

    ~SdlWindow() override {
#ifdef __ANDROID__
        gex::android::shutdown_input();
#endif
        if (rgb_texture)
            SDL_DestroyTexture(rgb_texture);
        if (texture)
            SDL_DestroyTexture(texture);
        if (renderer)
            SDL_DestroyRenderer(renderer);
        if (window)
            SDL_DestroyWindow(window);
        if (video_initialized) {
            SDL_ShowCursor(SDL_ENABLE);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }

    bool open() {
        const GexSettings *settings = gex_settings_get();
        output_mode = settings ? settings->output_mode : GEX_OUTPUT_FULLSCREEN_WINDOW;
        scaling_filter = settings ? settings->scaling_filter : GEX_SCALING_NEAREST;
        vsync = settings ? (settings->vsync ? 1 : 0) : 1;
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
        (void)init_logical_w;
        SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");
        SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
        window_flags = SDL_WINDOW_FULLSCREEN;
        window = SDL_CreateWindow("GEX", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 0, 0, window_flags);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        fullscreen = true;
#elif defined(__EMSCRIPTEN__)
        window = SDL_CreateWindow("GEX", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                  init_logical_w * 2, height * 2, window_flags);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        fullscreen = false;
#else
        if (output_mode == GEX_OUTPUT_FULLSCREEN_WINDOW)
            window_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

        window = SDL_CreateWindow("GEX", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                  init_logical_w * windowed_scale, height * windowed_scale, window_flags);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        if (output_mode == GEX_OUTPUT_EXCLUSIVE_FULLSCREEN) {
            apply_native_exclusive_display_mode();
            if (SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN) != 0)
                SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
        fullscreen = (output_mode != GEX_OUTPUT_WINDOWED);
        SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
#endif

        const Uint32 renderer_flags = SDL_RENDERER_ACCELERATED | (vsync ? SDL_RENDERER_PRESENTVSYNC : 0u);
        renderer = SDL_CreateRenderer(window, -1, renderer_flags);
        if (!renderer)
            renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        if (!renderer) {
            std::fprintf(stderr, "GEX SDL2 renderer creation failed: %s\n", SDL_GetError());
            return false;
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        if (!sync_viewport())
            return false;

#ifdef __ANDROID__
        gex::android::init_input();
#else
        SDL_StartTextInput();
#endif
        return true;
    }

    gex::InputFrame read_actions(bool sample_primary) override {
        gex::InputFrame frame = gex::VideoWindow::read_actions(sample_primary);
#ifdef __ANDROID__
        gex::android::merge_input(sample_primary, frame);
#endif
        return frame;
    }

    bool pump() override {
#ifdef __EMSCRIPTEN__
        gex_pump_sound_worker();
#endif
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                return false;
#ifdef __ANDROID__
            if (event.type == SDL_APP_WILLENTERBACKGROUND) {
                keyboard().focus(false);
                continue;
            }
            if (event.type == SDL_APP_DIDENTERFOREGROUND) {
                keyboard().focus(true);
                sync_viewport();
                if (has_frame)
                    paint();
                continue;
            }
            if (event.type == SDL_CONTROLLERDEVICEADDED || event.type == SDL_CONTROLLERDEVICEREMOVED ||
                event.type == SDL_JOYDEVICEADDED || event.type == SDL_JOYDEVICEREMOVED) {
                gex::android::handle_controller_event(event);
                continue;
            }
#endif
            if (event.type == SDL_WINDOWEVENT) {
                switch (event.window.event) {
                case SDL_WINDOWEVENT_CLOSE:
                    return false;
                case SDL_WINDOWEVENT_FOCUS_GAINED:
                    keyboard().focus(true);
                    break;
                case SDL_WINDOWEVENT_FOCUS_LOST:
                    keyboard().focus(false);
                    break;
                case SDL_WINDOWEVENT_EXPOSED:
                    if (has_frame)
                        paint();
                    break;
                case SDL_WINDOWEVENT_RESIZED:
                case SDL_WINDOWEVENT_SIZE_CHANGED: {
                    const int prev_width = texture_width;
                    sync_viewport();
                    if (has_frame && texture_width == prev_width)
                        paint();
                    break;
                }
                default:
                    break;
                }
            } else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                const bool down = event.type == SDL_KEYDOWN;
                if (down && event.key.keysym.sym == SDLK_F11 && event.key.repeat == 0) {
                    toggle_fullscreen();
                    continue;
                }
                keyboard().key(virtual_key(event.key.keysym.sym), down);
                if (down) {
                    switch (event.key.keysym.sym) {
                    case SDLK_RETURN:
                    case SDLK_KP_ENTER:
                        keyboard().character('\r');
                        break;
                    case SDLK_BACKSPACE:
                        keyboard().character('\b');
                        break;
                    case SDLK_ESCAPE:
                        keyboard().character(0x1b);
                        break;
                    default:
                        break;
                    }
                }
            } else if (event.type == SDL_TEXTINPUT) {
                const auto ch = static_cast<unsigned char>(event.text.text[0]);
                if (ch != 0 && event.text.text[1] == '\0')
                    keyboard().character(ch);
            }
        }
        return window != nullptr;
    }

    bool present(gex::FrameView frame) override {
        if (!window || !renderer)
            return false;
        const int frameWidth = frame.width > 0 ? frame.width : width;
        if (!ensure_texture(frameWidth))
            return false;
        if (presenting_rgb) {
            presenting_rgb = false;
            SDL_RenderSetLogicalSize(renderer, texture_width, height);
        }
        for (int y = 0; y < height; ++y) {
            std::uint32_t *dst = pixels.data() + y * frameWidth;
            const std::uint16_t *src = frame.pixels + y * frame.pitch;
            for (int x = 0; x < frameWidth; ++x)
                dst[x] = 0xff000000u | gex::frame_rgb(src[x]);
        }
        if (SDL_UpdateTexture(texture, nullptr, pixels.data(), frameWidth * static_cast<int>(sizeof(std::uint32_t))) !=
            0)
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
        if (!window || !renderer || !frame.pixels || frame.width <= 0 || frame.height <= 0 || frame.pitch_bytes <= 0)
            return false;
        if (!ensure_rgb_texture(frame.width, frame.height))
            return false;
        if (!presenting_rgb) {
            presenting_rgb = true;
            SDL_RenderSetLogicalSize(renderer, rgb_width, rgb_height);
        }
        if (SDL_UpdateTexture(rgb_texture, nullptr, frame.pixels, frame.pitch_bytes) != 0)
            return false;
        has_frame = true;
        paint();
        return true;
    }

  private:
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
        if (presenting_rgb)
            SDL_RenderSetLogicalSize(renderer, rgb_width, rgb_height);
        return true;
    }
    bool ensure_texture(int targetWidth) {
        if (texture && texture_width == targetWidth)
            return true;
        if (texture) {
            SDL_DestroyTexture(texture);
            texture = nullptr;
        }
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, targetWidth, height);
        if (!texture) {
            std::fprintf(stderr, "GEX SDL2 texture creation failed: %s\n", SDL_GetError());
            return false;
        }
#if SDL_VERSION_ATLEAST(2, 0, 12)
        SDL_SetTextureScaleMode(texture,
                                scaling_filter == GEX_SCALING_BILINEAR ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
#endif
        texture_width = targetWidth;
        pixels.assign(static_cast<size_t>(targetWidth) * height, 0xff000000u);
        SDL_RenderSetLogicalSize(renderer, targetWidth, height);
        return true;
    }

    bool sync_viewport() {
        int outW = 0, outH = 0;
        if (renderer && SDL_GetRendererOutputSize(renderer, &outW, &outH) != 0)
            SDL_GetWindowSize(window, &outW, &outH);
        const int targetWidth = gex_renderer_configured_width(outW, outH);
        gex_renderer_set_viewport_width(targetWidth);
        if (!ensure_texture(targetWidth))
            return false;
        if (presenting_rgb && rgb_width > 0 && rgb_height > 0)
            SDL_RenderSetLogicalSize(renderer, rgb_width, rgb_height);
        else if (renderer && texture_width > 0)
            SDL_RenderSetLogicalSize(renderer, texture_width, height);
        return true;
    }

    void set_output_mode(int mode) override {
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__)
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
            const int win_w = (texture_width > 0 ? texture_width : width) * windowed_scale;
            SDL_SetWindowSize(window, win_w, height * windowed_scale);
            SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
        SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
        const int prev_width = texture_width;
        sync_viewport();
        if (has_frame && texture_width == prev_width)
            paint();
#endif
    }

    void apply_aspect_ratio_now(int mode) {
        if (!window || !renderer)
            return;
        int outW = 0, outH = 0;
        if (SDL_GetRendererOutputSize(renderer, &outW, &outH) != 0)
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
        if (!window || !renderer)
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
        if (filter < GEX_SCALING_NEAREST || filter > GEX_SCALING_BILINEAR)
            filter = GEX_SCALING_NEAREST;
        scaling_filter = filter;
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, scaling_filter == GEX_SCALING_BILINEAR ? "1" : "0");
#if SDL_VERSION_ATLEAST(2, 0, 12)
        const SDL_ScaleMode mode =
            scaling_filter == GEX_SCALING_BILINEAR ? SDL_ScaleModeLinear : SDL_ScaleModeNearest;
        if (texture)
            SDL_SetTextureScaleMode(texture, mode);
        if (rgb_texture)
            SDL_SetTextureScaleMode(rgb_texture, mode);
#endif
        if (has_frame)
            paint();
    }

    void set_vsync(int enabled) override {
        const int next = enabled ? 1 : 0;
        if (vsync == next)
            return;
        vsync = next;
#if SDL_VERSION_ATLEAST(2, 0, 18)
        if (renderer)
            SDL_RenderSetVSync(renderer, vsync);
#endif
    }

    void toggle_fullscreen() {
        const int next_mode = fullscreen ? GEX_OUTPUT_WINDOWED : GEX_OUTPUT_FULLSCREEN_WINDOW;
        gex_settings_mut()->output_mode = next_mode;
        gex_settings_save();
        set_output_mode(next_mode);
    }

    void paint() {
        SDL_RenderClear(renderer);
        SDL_Texture *active = (presenting_rgb && rgb_texture) ? rgb_texture : texture;
        if (active)
            SDL_RenderCopy(renderer, active, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    }

    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    SDL_Texture *texture = nullptr;
    SDL_Texture *rgb_texture = nullptr;
    int texture_width = 0;
    int rgb_width = 0;
    int rgb_height = 0;
    int output_mode = GEX_OUTPUT_FULLSCREEN_WINDOW;
    int scaling_filter = GEX_SCALING_NEAREST;
    int vsync = 1;
    bool video_initialized = false;
    bool fullscreen = false;
    bool has_frame = false;
    bool presenting_rgb = false;
    bool pending_aspect_sync = false;
    int pending_aspect_mode = GEX_ASPECT_DISPLAY;
    std::vector<std::uint32_t> pixels;
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    auto window = std::make_unique<SdlWindow>();
    if (window->open())
        return window;
    std::fputs("Could not open an SDL2 window for GEX\n", stderr);
    return nullptr;
}

extern "C" bool gex_platform_show_error_dialog(int, const char *) {
    return false;
}
