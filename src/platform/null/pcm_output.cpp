#include "../pcm_output.h"
#include "../pcm_output_state.h"

#include <array>
#include <chrono>
#include <new>
#include <system_error>
#include <thread>

namespace {

class NullPcmOutput final : public PcmOutput {
  public:
    using PcmOutput::PcmOutput;
    ~NullPcmOutput() override {
        close();
    }

    void start() {
        worker = std::thread(&NullPcmOutput::run, this);
    }

  private:
    void stop_backend() override {
        if (worker.joinable())
            worker.join();
    }

    void run() {
        using Clock = std::chrono::steady_clock;
        constexpr auto period = std::chrono::milliseconds(10);
        constexpr auto frame_bytes = 2 * sizeof(std::int16_t);
        std::array<std::uint8_t, ((pcm_output_rate + 99) / 100) * frame_bytes> discard{};
        unsigned remainder = 0;
        auto deadline = Clock::now() + period;
        std::unique_lock<std::mutex> guard(mutex);
        while (!changed.wait_until(guard, deadline, [this] { return closed; })) {
            remainder += pcm_output_rate;
            const auto frames = remainder / 100;
            remainder %= 100;
            guard.unlock();
            render(discard.data(), frames * frame_bytes);
            guard.lock();
            deadline += period;
            const auto now = Clock::now();
            if (deadline <= now)
                deadline = now + period;
        }
    }

    std::thread worker;
};

} // namespace

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix)
        return {};
    try {
        auto output = std::make_shared<NullPcmOutput>(mix, context);
        output->start();
        return output;
    } catch (const std::bad_alloc &) {
        return {};
    } catch (const std::system_error &) {
        return {};
    }
}
