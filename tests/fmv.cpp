#include "gex/platform/video.h"
#include "gex/game/settings.h"
#include "gex/platform/graphics_api.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

class RecordingVideoWindow final : public gex::VideoWindow {
  public:
    explicit RecordingVideoWindow(int cancel_after, gex::VideoWindow *display = nullptr)
        : limit(cancel_after), display(display) {}

    bool pump() override {
        return !display || display->pump();
    }

    bool present(gex::FrameView) override {
        return true;
    }

    bool present_rgb(gex::RgbFrameView frame) override {
        if (!frame.pixels || frame.width <= 0 || frame.height <= 0 || frame.pitch_bytes < frame.width * 4)
            return false;
        if (display && !display->present_rgb(frame))
            return false;
        last_width = frame.width;
        last_height = frame.height;
        ++frames;
        if (const char *directory = std::getenv("GEX_FMV_DUMP_DIR"); directory && (frames <= 2 || frames == 30)) {
            const auto path =
                std::string(directory) + "/" + std::to_string(movie) + "-" + std::to_string(frames) + ".rgb";
            FILE *file = std::fopen(path.c_str(), "wb");
            if (!file)
                return false;
            for (int y = 0; y < frame.height; ++y)
                for (int x = 0; x < frame.width; ++x) {
                    const auto pixel = frame.pixels[y * (frame.pitch_bytes / 4) + x];
                    const unsigned char rgb[] = {static_cast<unsigned char>(pixel >> 16),
                                                 static_cast<unsigned char>(pixel >> 8),
                                                 static_cast<unsigned char>(pixel)};
                    std::fwrite(rgb, 1, sizeof(rgb), file);
                }
            std::fclose(file);
        }
        if (frames >= limit)
            gex_cancel_intro_video();
        return true;
    }

    int frames{0};
    int last_width{0};
    int last_height{0};
    int movie{};

  private:
    int limit;
    gex::VideoWindow *display;
};

} // namespace

int main(int argc, char **argv) {
    const char *renderer = std::getenv("GEX_FMV_RENDERER");
    const int limit = std::getenv("GEX_FMV_DUMP_DIR") || renderer ? 30 : 3;
    std::unique_ptr<gex::VideoWindow> display;
    if (renderer) {
        auto *settings = gex_settings_mut();
        settings->output_mode = GEX_OUTPUT_WINDOWED;
        settings->windowed_scale = 1;
        settings->renderer_api = std::atoi(renderer);
        display = gex::VideoWindow::create();
        if (!display || static_cast<int>(gex::active_graphics_api()) != settings->renderer_api) {
            std::fputs("FAIL: requested FMV renderer unavailable\n", stderr);
            return 1;
        }
        std::printf("Graphics API: %s\n", gex::graphics_api_name(gex::active_graphics_api()));
    }
    RecordingVideoWindow window(limit, display.get());
    gex::bind_video_window(&window);

    volatile int32_t missing_done = 0;
    if (gex_queue_intro_video("AVI\\DOES_NOT_EXIST.AVI", &missing_done)) {
        std::fputs("FAIL: missing AVI unexpectedly succeeded\n", stderr);
        gex::bind_video_window(nullptr);
        return 1;
    }

    for (int i = 1; i < argc; ++i) {
        window.frames = 0;
        window.movie = i - 1;
        window.last_width = 0;
        window.last_height = 0;
        volatile int32_t done = 0;
        if (!gex_queue_intro_video(argv[i], &done)) {
            std::fprintf(stderr, "FAIL: could not play %s\n", argv[i]);
            gex::bind_video_window(nullptr);
            return 1;
        }
        if (done != 1 || window.frames < limit || window.last_width != 320 || window.last_height != 240) {
            std::fprintf(stderr, "FAIL: %s done=%d frames=%d size=%dx%d\n", argv[i], static_cast<int>(done),
                         window.frames, window.last_width, window.last_height);
            gex::bind_video_window(nullptr);
            return 1;
        }
        std::printf("PASS: %s (%d frames @ %dx%d)\n", argv[i], window.frames, window.last_width, window.last_height);
    }

    gex::bind_video_window(nullptr);
    return 0;
}
