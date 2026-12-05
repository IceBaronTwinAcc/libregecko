#include "gex/platform/video.h"
#include "gex/engine/render_api.h"

#include <SDL.h>

#include <cstdio>
#include <cstdint>
#include <vector>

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
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
            std::fprintf(stderr, "GEX SDL2 video initialization failed: %s\n", SDL_GetError());
            return false;
        }
        video_initialized = true;

        window = SDL_CreateWindow("GEX", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width * windowed_scale,
                                  height * windowed_scale, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_RESIZABLE);
        if (!window) {
            std::fprintf(stderr, "GEX SDL2 window creation failed: %s\n", SDL_GetError());
            return false;
        }
        fullscreen = true;
        SDL_ShowCursor(SDL_DISABLE);

        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer)
            renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
        if (!renderer) {
            std::fprintf(stderr, "GEX SDL2 renderer creation failed: %s\n", SDL_GetError());
            return false;
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        if (!sync_viewport())
            return false;

        SDL_StartTextInput();
        return true;
    }

    bool pump() override {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT)
                return false;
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
                case SDL_WINDOWEVENT_SIZE_CHANGED:
                    sync_viewport();
                    if (has_frame)
                        paint();
                    break;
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
        SDL_SetTextureScaleMode(rgb_texture, SDL_ScaleModeNearest);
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
        SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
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
        return true;
    }

    void toggle_fullscreen() {
        fullscreen = !fullscreen;
        SDL_SetWindowFullscreen(window, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
        if (!fullscreen) {
            SDL_SetWindowSize(window, texture_width * windowed_scale, height * windowed_scale);
            SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
        SDL_ShowCursor(fullscreen ? SDL_DISABLE : SDL_ENABLE);
        sync_viewport();
        if (has_frame)
            paint();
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
    bool video_initialized = false;
    bool fullscreen = false;
    bool has_frame = false;
    bool presenting_rgb = false;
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
