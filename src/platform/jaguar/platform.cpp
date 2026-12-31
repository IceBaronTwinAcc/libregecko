#include "gex/platform/video.h"
#include "gex/platform/graphics_api.h"
#include "gex/platform/timer.h"
#include "gex/game/globals.h"

#include <cstdio>

namespace {
gex::InputBackend *input;
gex::VideoWindow *window;
gex::VideoPlayerBackend *movie;
} // namespace

extern "C" {
extern volatile int gGameMainLoopState;
int gWindowGameFocused = 1;
void *gMainWindowHandle;
bool gex_platform_show_error_dialog(int, const char *) {
    return false;
}
bool gex_platform_read_joystick(unsigned, GexJoystickState *) {
    return false;
}
void gex_read_actions(gex::InputFrame *frame, bool primary) {
    *frame = input ? input->poll(primary) : gex::InputFrame{};
}
bool gex_read_joystick(unsigned id, GexJoystickState *state) {
    return input && input->read_joystick(id, state);
}
void gex_post_window_close() {
    gGameMainLoopState = 2;
}
void gex_wait_for_input(std::uint32_t duration) {
    gex_sleep(duration);
}
bool gex_queue_intro_video(const char *, volatile int32_t *) {
    return false;
}
void gex_cancel_intro_video() {}
int gex_present_frame(const std::uint16_t *) {
    return 0;
}
int gex_present_frame_sized(const std::uint16_t *, int) {
    return 0;
}
bool gex_present_rgb32_frame(const std::uint32_t *, int, int) {
    return false;
}
void gex_video_apply_settings(int, int, int, int, int, int, int, int) {}
void video_apply_display_mode(int) {}
int video_apply_display_mode_impl(int) {
    return 0;
}
void video_resume_avi() {}
int video_pause_avi_impl() {
    return 0;
}
int gex_platform_save_available() {
    return 0;
}
int gex_platform_save_read(void *, std::size_t, std::size_t *bytes) {
    if (bytes)
        *bytes = 0;
    return 0;
}
int gex_platform_save_write(const void *, std::size_t) {
    return 0;
}
int gex_platform_settings_read(void *, std::size_t, std::size_t *bytes) {
    if (bytes)
        *bytes = 0;
    return 0;
}
int gex_platform_settings_write(const void *, std::size_t) {
    return 0;
}
int gex_platform_touch_layout_read(void *, std::size_t, std::size_t *bytes) {
    if (bytes)
        *bytes = 0;
    return 0;
}
int gex_platform_touch_layout_write(const void *, std::size_t) {
    return 0;
}
}

void gex::bind_input_backend(InputBackend *backend) {
    input = backend;
}
gex::InputBackend *gex::active_input_backend() {
    return input;
}
void gex::bind_video_window(VideoWindow *value) {
    window = value;
}
void gex::bind_video_player(VideoPlayerBackend *value) {
    movie = value;
}
gex::VideoPlayerBackend *gex::active_video_player() {
    return movie;
}
int gex::graphics_api_count() {
    return 1;
}
gex::GraphicsApi gex::graphics_api_at(int) {
    return GraphicsApi::software;
}
gex::GraphicsApi gex::active_graphics_api() {
    return GraphicsApi::software;
}
const char *gex::graphics_api_name(GraphicsApi) {
    return "Software";
}
