#pragma once

#include <cstddef>
#include <cstdint>

extern "C" {
int gex_settings_perf_overlay_enabled(void);
}

namespace gex {

constexpr int kPerfOverlayGlyphWidth = 5;
constexpr int kPerfOverlayGlyphHeight = 7;
constexpr int kPerfOverlayCharStep = 7;
constexpr char kPerfOverlayGlyphChars[] = "0123456789.FPSmsLXY-%C";
constexpr std::size_t kPerfOverlayGlyphCount = sizeof(kPerfOverlayGlyphChars) - 1;

extern const std::uint8_t kPerfOverlayGlyphs[kPerfOverlayGlyphCount][kPerfOverlayGlyphHeight];

struct PerfOverlaySnapshot {
    bool enabled{false};
    char line1[40]{};
    char line2[40]{};
    std::uint32_t line1_argb{0xFFFFFFFFu};
    std::uint32_t fps_x10{0};
    std::uint32_t frame_time_x10{0};
    unsigned load_pct{0};
};

std::uint64_t perf_overlay_now_us();
void perf_overlay_add_wait_us(std::uint64_t wait_us);
void perf_overlay_on_frame();
void perf_overlay_reset();
void perf_overlay_sample_window(std::uint32_t frames, std::uint64_t dt_us, std::uint64_t wait_us, bool fps60);
PerfOverlaySnapshot perf_overlay_snapshot();

void perf_overlay_draw_rgb555(std::uint16_t *fb, int width, int height, int pitch);
void perf_overlay_draw_rgb32(std::uint32_t *fb, int width, int height, int pitch);

class PerfWaitScope {
  public:
    PerfWaitScope() : active_(gex_settings_perf_overlay_enabled() != 0), start_us_(active_ ? perf_overlay_now_us() : 0) {}
    ~PerfWaitScope() {
        if (active_) {
            const std::uint64_t now = perf_overlay_now_us();
            if (now > start_us_)
                perf_overlay_add_wait_us(now - start_us_);
        }
    }

    PerfWaitScope(const PerfWaitScope &) = delete;
    PerfWaitScope &operator=(const PerfWaitScope &) = delete;

  private:
    bool active_;
    std::uint64_t start_us_;
};

} // namespace gex
