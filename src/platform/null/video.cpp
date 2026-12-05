#include "gex/platform/video.h"

#include <memory>

namespace {

class NullVideoWindow final : public gex::VideoWindow {
  public:
    bool pump() override {
        return true;
    }

    bool present(gex::FrameView frame) override {
        return frame.pixels && frame.pitch >= width;
    }
};

} // namespace

std::unique_ptr<gex::VideoWindow> gex::VideoWindow::create() {
    return std::make_unique<NullVideoWindow>();
}

extern "C" bool gex_platform_show_error_dialog(int, const char *) {
    return false;
}
