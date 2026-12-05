#include "gex/platform/video.h"

#include <cstdint>
#include <cstdio>

namespace {

class RecordingVideoWindow final : public gex::VideoWindow {
  public:
    explicit RecordingVideoWindow(int cancel_after) : limit(cancel_after) {}

    bool pump() override {
        return true;
    }

    bool present(gex::FrameView) override {
        return true;
    }

    bool present_rgb(gex::RgbFrameView frame) override {
        if (!frame.pixels || frame.width <= 0 || frame.height <= 0 || frame.pitch_bytes < frame.width * 4)
            return false;
        last_width = frame.width;
        last_height = frame.height;
        ++frames;
        if (frames >= limit)
            gex_cancel_intro_video();
        return true;
    }

    int frames{0};
    int last_width{0};
    int last_height{0};

  private:
    int limit;
};

} // namespace

int main(int argc, char **argv) {
    RecordingVideoWindow window(3);
    gex::bind_video_window(&window);

    volatile int32_t missing_done = 0;
    if (gex_queue_intro_video("AVI\\DOES_NOT_EXIST.AVI", &missing_done)) {
        std::fputs("FAIL: missing AVI unexpectedly succeeded\n", stderr);
        gex::bind_video_window(nullptr);
        return 1;
    }

    for (int i = 1; i < argc; ++i) {
        window.frames = 0;
        window.last_width = 0;
        window.last_height = 0;
        volatile int32_t done = 0;
        if (!gex_queue_intro_video(argv[i], &done)) {
            std::fprintf(stderr, "FAIL: could not play %s\n", argv[i]);
            gex::bind_video_window(nullptr);
            return 1;
        }
        if (done != 1 || window.frames < 3 || window.last_width != 320 || window.last_height != 240) {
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
