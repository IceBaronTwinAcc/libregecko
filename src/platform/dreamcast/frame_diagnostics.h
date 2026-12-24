#pragma once

#ifdef GEX_DC_FRAME_DIAGNOSTICS
#include <arch/irq.h>
#include <arch/timer.h>
#include <kos/thread.h>

#include <array>
#include <cstdint>
#endif

namespace gex::dc {

enum class FrameWork {
    texture_upload,
    disc_read,
    spu_upload,
    gpu_wait,
    audio_lock,
    audio_device,
    texture_view,
    atlas_bake,
    sleep,
    count
};

#ifdef GEX_DC_FRAME_DIAGNOSTICS
struct FrameWorkSample {
    std::uint64_t us{};
    unsigned calls{};
};
inline std::array<FrameWorkSample, static_cast<unsigned>(FrameWork::count)> frame_work_samples{};
inline decltype(frame_work_samples) background_work_samples{};
inline kthread_t *frame_diagnostic_thread{};
struct FrameCpuSample {
    unsigned pc{}, pr{};
};
inline std::array<FrameCpuSample, 4> frame_cpu_samples{};
inline unsigned frame_cpu_sample_count{};

inline void sample_frame_cpu() {
    if (thd_get_current() == frame_diagnostic_thread && frame_cpu_sample_count < frame_cpu_samples.size()) {
        const auto *context = irq_get_context();
        frame_cpu_samples[frame_cpu_sample_count++] = {static_cast<unsigned>(context->pc),
                                                       static_cast<unsigned>(context->pr)};
    }
}

inline void init_frame_diagnostics() {
    frame_diagnostic_thread = thd_get_current();
}

class FrameWorkScope {
  public:
    explicit FrameWorkScope(FrameWork work) {
        auto &samples = thd_get_current() == frame_diagnostic_thread ? frame_work_samples : background_work_samples;
        sample_ = &samples[static_cast<unsigned>(work)];
        start_ = timer_us_gettime64();
    }
    ~FrameWorkScope() {
        const auto elapsed = timer_us_gettime64() - start_;
        const int old = irq_disable();
        sample_->us += elapsed;
        ++sample_->calls;
        irq_restore(old);
    }

  private:
    FrameWorkSample *sample_{};
    std::uint64_t start_{};
};
#else
inline void sample_frame_cpu() {}
inline void init_frame_diagnostics() {}
class FrameWorkScope {
  public:
    explicit FrameWorkScope(FrameWork) {}
};
#endif

} // namespace gex::dc
