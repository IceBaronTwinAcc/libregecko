#include "../pcm_output.h"
#include "../pcm_output_state.h"

#include <dc/sound/stream.h>
#include <dc/spu.h>
#include <kos/thread.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <memory>

namespace {

// 16384 bytes per stereo channel (~371 ms total, ~185 ms per half-buffer at 22050 Hz S16).
// Static SFX play directly on AICA hardware channels, so this stream only carries music and
// long voices and benefits from generous buffering without crackling or excessive SH-4 polling.
constexpr int kChannelBufferBytes = 16384;
constexpr int kMaxRequestBytes = kChannelBufferBytes * 2;

class DreamcastPcmOutput final : public PcmOutput {
  public:
    using PcmOutput::PcmOutput;

    ~DreamcastPcmOutput() override {
        close();
    }

    bool start() {
        stream_ = snd_stream_alloc(nullptr, kChannelBufferBytes);
        if (stream_ == SND_STREAM_INVALID)
            return false;
        snd_stream_set_callback_direct(stream_, &DreamcastPcmOutput::direct_callback);
        snd_stream_set_userdata(stream_, this);
        running_.store(true, std::memory_order_release);
        snd_stream_start(stream_, static_cast<int>(pcm_output_rate), 1);
        snd_stream_volume(stream_, 240);
        poll_thread_ = thd_create(0, &DreamcastPcmOutput::poll_entry, this);
        if (!poll_thread_) {
            running_.store(false, std::memory_order_release);
            snd_stream_stop(stream_);
            snd_stream_destroy(stream_);
            stream_ = SND_STREAM_INVALID;
            return false;
        }
        thd_set_prio(poll_thread_, PRIO_DEFAULT - 2);
        return true;
    }

  private:
    // Use direct transfer to bypass KOS snd_pcm16_split / snd_pcm16_split_unaligned, which
    // swap adjacent 16-bit sample pairs on little-endian SH-4 and degrade 22050 Hz music.
    static std::size_t direct_callback(snd_stream_hnd_t hnd, uintptr_t left, uintptr_t right,
                                       std::size_t size_req) {
        auto *self = static_cast<DreamcastPcmOutput *>(snd_stream_get_userdata(hnd));
        if (!self)
            return 0;
        const std::size_t total_bytes =
            std::min<std::size_t>(size_req, static_cast<std::size_t>(kMaxRequestBytes)) & ~std::size_t{7};
        if (total_bytes == 0)
            return 0;
        self->render(self->mix_buffer_, total_bytes);
        const std::size_t frames = total_bytes / 4;
        const auto *src = reinterpret_cast<const std::int16_t *>(self->mix_buffer_);
        auto *dst_l = self->left_buffer_;
        auto *dst_r = self->right_buffer_;
        for (std::size_t i = 0; i < frames; ++i) {
            dst_l[i] = src[i * 2];
            dst_r[i] = src[i * 2 + 1];
        }
        const std::size_t chan_bytes = frames * sizeof(std::int16_t);
        spu_memload_sq(left - SPU_RAM_UNCACHED_BASE, dst_l, chan_bytes);
        if (right)
            spu_memload_sq(right - SPU_RAM_UNCACHED_BASE, dst_r, chan_bytes);
        return total_bytes;
    }

    static void *poll_entry(void *arg) {
        auto *self = static_cast<DreamcastPcmOutput *>(arg);
        while (self->running_.load(std::memory_order_acquire)) {
            if (self->stream_ != SND_STREAM_INVALID)
                snd_stream_poll(self->stream_);
            thd_sleep(10);
        }
        return nullptr;
    }

    void stop_backend() override {
        running_.store(false, std::memory_order_release);
        if (poll_thread_) {
            thd_join(poll_thread_, nullptr);
            poll_thread_ = nullptr;
        }
        if (stream_ != SND_STREAM_INVALID) {
            snd_stream_stop(stream_);
            snd_stream_destroy(stream_);
            stream_ = SND_STREAM_INVALID;
        }
    }

    alignas(32) std::uint8_t mix_buffer_[kMaxRequestBytes]{};
    alignas(32) std::int16_t left_buffer_[kChannelBufferBytes / sizeof(std::int16_t)]{};
    alignas(32) std::int16_t right_buffer_[kChannelBufferBytes / sizeof(std::int16_t)]{};
    snd_stream_hnd_t stream_{SND_STREAM_INVALID};
    kthread_t *poll_thread_{nullptr};
    std::atomic<bool> running_{false};
};

} // namespace

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix)
        return {};
    auto output = std::make_shared<DreamcastPcmOutput>(mix, context);
    if (!output->start())
        return {};
    return output;
}
