#include "../pcm_output_state.h"
#include "pcm_resampler.h"
#include "gex/platform/timer.h"

#include <asndlib.h>
#include <gccore.h>

#include <atomic>
#include <cstdlib>
#include <memory>
#include <thread>

namespace {

std::atomic<bool> output_claimed{false};

class WiiPcmOutput final : public PcmOutput {
  public:
    using PcmOutput::PcmOutput;
    ~WiiPcmOutput() override {
        close();
    }

    void start() {
        ASND_Init();
        initialized = true;
        ASND_Pause(0);
        worker = std::thread(&WiiPcmOutput::run, this);
    }

  private:
    bool stopped() {
        std::lock_guard<std::mutex> guard(mutex);
        return closed;
    }

    void stop_backend() override {
        if (worker.joinable())
            worker.join();
        if (initialized) {
            ASND_StopVoice(0);
            ASND_End();
        }
        output_claimed.store(false);
    }

    void run() {
        unsigned index = 0;
        const auto fill = [&](unsigned buffer) {
            resampler.render(buffers[buffer], sizeof(buffers[buffer]) / 4,
                             [this](std::int16_t *samples, std::size_t bytes) {
                                 render(reinterpret_cast<std::uint8_t *>(samples), bytes);
                             });
        };
        fill(index);
        DCFlushRange(buffers[index], sizeof(buffers[index]));
        if (ASND_SetVoice(0, VOICE_STEREO_16BIT_BE, gex::wii::PcmResampler::output_rate, 0, buffers[index],
                          sizeof(buffers[index]), MAX_VOLUME, MAX_VOLUME, [](s32) {}) != SND_OK)
            std::abort();
        while (!stopped()) {
            index ^= 1;
            while (!stopped() && (ASND_TestPointer(0, buffers[index]) != 0 || !ASND_TestVoiceBufferReady(0)))
                gex_sleep(1);
            if (stopped())
                break;
            fill(index);
            DCFlushRange(buffers[index], sizeof(buffers[index]));
            // Readiness does not include pending DSP updates. Retry the same PCM without advancing the mixer.
            while (!stopped() && ASND_AddVoice(0, buffers[index], sizeof(buffers[index])) != SND_OK) {
                if (ASND_StatusVoice(0) == SND_UNUSED)
                    std::abort();
                gex_sleep(1);
            }
        }
    }

    // Two DSP quanta let ASND publish the successor before the current buffer ends.
    alignas(32) std::int16_t buffers[2][4096]{};
    gex::wii::PcmResampler resampler{pcm_output_rate};
    std::thread worker;
    bool initialized{};
};

} // namespace

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix || output_claimed.exchange(true))
        return {};
    try {
        auto output = std::make_shared<WiiPcmOutput>(mix, context);
        output->start();
        return output;
    } catch (const std::bad_alloc &) {
        output_claimed.store(false);
        return {};
    } catch (const std::system_error &) {
        output_claimed.store(false);
        return {};
    }
}
