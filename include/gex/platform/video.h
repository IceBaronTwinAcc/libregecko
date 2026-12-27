#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include "gex/platform/input.h"

namespace gex {

struct FrameView {
    const std::uint16_t *pixels{};
    int pitch{};
    int width{320};
};

struct RgbFrameView {
    const std::uint32_t *pixels{};
    int pitch_bytes{};
    int width{};
    int height{};
    bool apply_upscale{false};
};

inline std::uint32_t frame_rgb(std::uint16_t pixel) {
    const auto expand = [](unsigned v) { return (v << 3) | (v >> 2); };
    const unsigned r = expand(pixel & 31u);
    const unsigned g = expand((pixel >> 5) & 31u);
    const unsigned b = expand((pixel >> 10) & 31u);
    return (r << 16) | (g << 8) | b;
}

class Keyboard {
  public:
    void focus(bool focused);
    bool focused() const {
        return has_focus;
    }
    void key(unsigned code, bool down);
    void character(unsigned char ch) {
        pending_character = ch;
    }
    unsigned char take_character();
    short async_state(unsigned code);
    InputFrame read_actions(bool sample_primary);

  private:
    bool has_focus{true};
    std::array<unsigned char, 256> keys{};
    unsigned char pending_character{};
};

class VideoWindow {
  public:
    static constexpr int width = 320;
    static constexpr int height = 224;

    virtual ~VideoWindow() = default;
    virtual bool pump() = 0;
    virtual bool wait_for_input(std::uint32_t) {
        return false;
    }
    virtual bool gamepad_skip_pressed() {
        return false;
    }
    virtual bool present(FrameView frame) = 0;
    virtual bool present_rgb(RgbFrameView frame) {
        (void)frame;
        return false;
    }
    virtual void *native_handle() const {
        return nullptr;
    }
    virtual void set_output_mode(int mode) {
        (void)mode;
    }
    virtual void set_aspect_ratio(int mode) {
        (void)mode;
    }
    virtual void set_scaling_filter(int filter) {
        (void)filter;
    }
    virtual void set_upscale_filter(int filter) {
        (void)filter;
    }
    virtual void set_deband(int enabled) {
        (void)enabled;
    }
    virtual void set_image_fit(int fit) {
        (void)fit;
    }
    virtual void set_vsync(int enabled) {
        (void)enabled;
    }
    virtual void set_windowed_scale(int scale) {
        (void)scale;
    }

    Keyboard &keyboard() {
        return keys;
    }
    virtual InputFrame read_actions(bool sample_primary);

    static std::unique_ptr<VideoWindow> create();

  private:
    Keyboard keys;
};

void bind_video_window(VideoWindow *window);

class VideoPlayerBackend {
  public:
    virtual ~VideoPlayerBackend() = default;
    virtual bool play(const char *path, volatile int32_t *completion) = 0;
    virtual void cancel() = 0;
    virtual void pause() {}
    virtual void resume() {}
};

// Non-owning. Bind before GameMain to override default FMV playback (e.g. Dreamcast RoQ/YUV422).
void bind_video_player(VideoPlayerBackend *player);
VideoPlayerBackend *active_video_player();

} // namespace gex

extern "C" {
bool gex_platform_show_error_dialog(int type, const char *text);
void gex_post_window_close();
void gex_wait_for_input(std::uint32_t milliseconds);
bool gex_queue_intro_video(const char *path, volatile int32_t *status);
void gex_cancel_intro_video();
int gex_present_frame(const std::uint16_t *pixels);
int gex_present_frame_sized(const std::uint16_t *pixels, int width);
bool gex_present_rgb32_frame(const std::uint32_t *pixels, int width, int height);
void gex_video_apply_settings(int output_mode, int aspect_ratio, int scaling_filter, int vsync, int windowed_scale,
                              int upscale_filter, int image_fit, int deband);
}
