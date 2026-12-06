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

// 8192 bytes per stereo channel (~185 ms total, ~92.8 ms per half-buffer at 22050 Hz S16).
// Keeping each refill to 2048 stereo frames (4096 bytes/ch) ensures:
// 1. Gex's 22050-byte music ring (11025-byte halves refilled every 100 ms by SoundThread)
//    is never overrun by a single mix burst.
// 2. Mixing + FIFO-paced spu_memload completes in ~1.5 ms instead of stalling the 60 FPS loop.
constexpr int kChannelBufferBytes = 8192;
constexpr int kMaxRequestBytes = kChannelBufferBytes * 2;

// Balance music stream level (~59% of AICA 16-bit DAC full scale) with AICA SFX (130)
// and FMV streams (150) while preserving headroom against DAC clipping.
constexpr int kDcMusicBaseVolume = 150;

std::mutex &dc_stream_mutex() {
    static std::mutex mutex;
    return mutex;
}

snd_stream_hnd_t g_active_dc_stream = SND_STREAM_INVALID;
int g_dc_master_volume_pct = 100;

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
        {
            std::lock_guard<std::mutex> guard(dc_stream_mutex());
            g_active_dc_stream = stream_;
            snd_stream_volume(stream_, (kDcMusicBaseVolume * g_dc_master_volume_pct) / 100);
        }
        poll_thread_ = thd_create(0, &DreamcastPcmOutput::poll_entry, this);
        if (!poll_thread_) {
            running_.store(false, std::memory_order_release);
            snd_stream_stop(stream_);
            snd_stream_destroy(stream_);
            stream_ = SND_STREAM_INVALID;
            return false;
        }
        thd_set_prio(poll_thread_, PRIO_DEFAULT - 1);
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
        // Use serialized, FIFO-paced G2 PIO (dc_spu_memload -> spu_memload) rather than
        // spu_memload_sq so every 32-byte burst respects the Dreamcast G2 FIFO (g2_fifo_wait),
        // never interleaves across threads, and never contends with PVR Store Queues.
        dc_spu_memload(left - SPU_RAM_UNCACHED_BASE, dst_l, chan_bytes);
        if (right)
            dc_spu_memload(right - SPU_RAM_UNCACHED_BASE, dst_r, chan_bytes);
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
            {
                std::lock_guard<std::mutex> guard(dc_stream_mutex());
                if (g_active_dc_stream == stream_)
                    g_active_dc_stream = SND_STREAM_INVALID;
            }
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

void dc_pcm_set_master_volume(int percent) {
    const int clamped = std::clamp(percent, 0, 100);
    std::lock_guard<std::mutex> guard(dc_stream_mutex());
    g_dc_master_volume_pct = clamped;
    if (g_active_dc_stream != SND_STREAM_INVALID)
        snd_stream_volume(g_active_dc_stream, (kDcMusicBaseVolume * clamped) / 100);
}

namespace {
std::mutex &spu_upload_mutex() {
    static std::mutex mutex;
    return mutex;
}
} // namespace

void dc_spu_memload(std::uintptr_t dst, const void *src, std::size_t length) {
    if (!src || length == 0)
        return;
    // KOS spu_memload() calls g2_fifo_wait() outside g2_lock(), so serialize all SPU
    // uploads across threads to guarantee two threads cannot race into the 32-byte G2 FIFO.
    std::lock_guard<std::mutex> guard(spu_upload_mutex());
    spu_memload(dst, const_cast<void *>(src), length);
}

void dc_spu_memset(std::uintptr_t dst, std::uint32_t value, std::size_t length) {
    if (length == 0)
        return;
    std::lock_guard<std::mutex> guard(spu_upload_mutex());
    spu_memset(dst, value, length);
}

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix)
        return {};
    auto output = std::make_shared<DreamcastPcmOutput>(mix, context);
    if (!output->start())
        return {};
    return output;
}
