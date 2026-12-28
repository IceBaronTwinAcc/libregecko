#include "gex/platform/video.h"
#include "gex/platform/timer.h"
#include "gex/platform/graphics_api.h"
#include "gex/platform/renderer.h"
#include "gex/platform/input_demo.h"
#ifdef GEX_HAVE_BGFX
#include "bgfx/renderer.h"
#endif

#ifdef GEX_HAVE_FFMPEG
#include "ffmpeg_video.h"
#endif

#include <atomic>
#include <cstdio>
#include <cstdlib>

namespace {
gex::VideoWindow *display;
gex::InputBackend *input_backend;
gex::VideoPlayerBackend *video_player;
std::atomic<bool> posted_close{false};
} // namespace

int gex::graphics_api_count() {
#ifdef GEX_HAVE_BGFX
    return 1 + static_cast<int>(BgfxRenderer::supported_apis().size());
#else
    return 1;
#endif
}

gex::GraphicsApi gex::graphics_api_at(int index) {
#ifdef GEX_HAVE_BGFX
    const auto &apis = BgfxRenderer::supported_apis();
    if (index > 0 && index <= static_cast<int>(apis.size()))
        return apis[index - 1];
#endif
    return GraphicsApi::software;
}

gex::GraphicsApi gex::active_graphics_api() {
#ifdef GEX_HAVE_BGFX
    if (const auto *renderer = dynamic_cast<BgfxRenderer *>(active_renderer()))
        return renderer->graphics_api();
#endif
    return GraphicsApi::software;
}

const char *gex::graphics_api_name(GraphicsApi api) {
    switch (api) {
    case GraphicsApi::opengl:
        return "OpenGL";
    case GraphicsApi::opengles:
        return "OpenGL ES";
    case GraphicsApi::webgl2:
        return "WebGL 2";
    case GraphicsApi::vulkan:
        return "Vulkan";
    case GraphicsApi::metal:
        return "Metal";
    case GraphicsApi::direct3d11:
        return "Direct3D 11";
    case GraphicsApi::direct3d12:
        return "Direct3D 12";
    case GraphicsApi::automatic:
        return graphics_api_name(active_graphics_api());
    default:
        return "Software";
    }
}

extern "C" {
int gWindowGameFocused = 1;
extern volatile int gGameMainLoopState;
void *gMainWindowHandle;
}

void gex::bind_video_window(VideoWindow *window) {
    display = window;
    gMainWindowHandle = window ? window->native_handle() : nullptr;
}

extern "C" void gex_video_apply_settings(int output_mode, int aspect_ratio, int scaling_filter, int vsync,
                                         int windowed_scale, int upscale_filter, int image_fit, int deband) {
    if (!display)
        return;
    display->set_windowed_scale(windowed_scale);
    display->set_output_mode(output_mode);
    display->set_aspect_ratio(aspect_ratio);
    display->set_scaling_filter(scaling_filter);
    display->set_upscale_filter(upscale_filter);
    display->set_deband(deband);
    display->set_image_fit(image_fit);
    display->set_vsync(vsync);
}

void gex::bind_input_backend(InputBackend *backend) {
    input_backend = backend;
}

gex::InputBackend *gex::active_input_backend() {
    return input_backend;
}

void gex::bind_video_player(VideoPlayerBackend *player) {
    video_player = player;
}

gex::VideoPlayerBackend *gex::active_video_player() {
    return video_player;
}

extern "C" void gex_read_actions(gex::InputFrame *frame, bool sample_primary) {
    const bool closing = posted_close.exchange(false, std::memory_order_relaxed);
    const bool open = display && !closing && display->pump();
    if (gex::demo::replaying() && (!display || open)) {
        if (!gex::demo::replay_poll(*frame, sample_primary))
            gGameMainLoopState = 2;
        gWindowGameFocused = frame->focused;
        return;
    }
    gex::demo::begin_poll();
    if (input_backend && (!display || open)) {
        *frame = input_backend->poll(sample_primary);
        gWindowGameFocused = frame->focused;
        gex::demo::record_poll(*frame, sample_primary);
        return;
    }
    *frame = open ? display->read_actions(sample_primary) : gex::InputFrame{};
    if (!open)
        frame->focused = false;
    gWindowGameFocused = frame->focused;
    if (display && !open) {
        gGameMainLoopState = 2;
        gex::bind_video_window(nullptr);
    }
    gex::demo::record_poll(*frame, sample_primary);
}

extern "C" bool gex_read_joystick(unsigned id, GexJoystickState *state) {
    return input_backend ? input_backend->read_joystick(id, state) : gex_platform_read_joystick(id, state);
}

extern "C" void gex_post_window_close() {
    posted_close.store(true, std::memory_order_relaxed);
}

extern "C" void gex_wait_for_input(std::uint32_t milliseconds) {
    if (!display || !display->wait_for_input(milliseconds))
        gex_sleep(milliseconds < 8 ? milliseconds : 8);
}

extern "C" bool gex_queue_intro_video(const char *path, volatile int32_t *status) {
    if (video_player)
        return video_player->play(path, status);
#ifdef GEX_HAVE_FFMPEG
    if (display)
        return gex::ffmpeg_play_video(display, path, status);
#else
    (void)status;
#endif
    std::fprintf(stderr, "GEX intro video unavailable: %s\n", path);
    return false;
}

extern "C" void gex_cancel_intro_video() {
    if (video_player) {
        video_player->cancel();
        return;
    }
#ifdef GEX_HAVE_FFMPEG
    gex::ffmpeg_cancel_video();
#endif
}

extern "C" int gex_present_frame_sized(const std::uint16_t *pixels, int width) {
    if (!display)
        return 0;
    const int frameWidth = width > 0 ? width : gex::VideoWindow::width;
    if (!display->present({pixels, 1024, frameWidth})) {
        std::fputs("GEX framebuffer presentation failed\n", stderr);
        std::abort();
    }
    return 1;
}

extern "C" int gex_present_frame(const std::uint16_t *pixels) {
    return gex_present_frame_sized(pixels, gex::VideoWindow::width);
}

extern "C" bool gex_present_rgb32_frame(const std::uint32_t *pixels, int width, int height) {
    if (!display || !pixels || width <= 0 || height <= 0)
        return false;
    return display->present_rgb({pixels, width * 4, width, height, true});
}

extern "C" {
void video_apply_display_mode(int) {}
void video_resume_avi() {
    if (video_player)
        video_player->resume();
}
int video_pause_avi_impl() {
    if (video_player)
        video_player->pause();
    return 0;
}
int video_apply_display_mode_impl(int) {
    return 0;
}
}
