#include "../pcm_output.h"

#include <windows.h>
#include <mmsystem.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <new>
#include <thread>

struct PcmOutput {
    static constexpr std::size_t kBufferCount = 4;
    static constexpr std::size_t kFramesPerBuffer = 512;
    static constexpr std::size_t kBytesPerBuffer = kFramesPerBuffer * 2 * sizeof(std::int16_t);

    PcmOutput(PcmMix callback, void *userdata) : mix(callback), context(userdata) {}

    ~PcmOutput() {
        close();
    }

    bool start() {
        event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (!event)
            return false;

        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_PCM;
        format.nChannels = 2;
        format.nSamplesPerSec = pcm_output_rate;
        format.wBitsPerSample = 16;
        format.nBlockAlign = static_cast<WORD>(format.nChannels * (format.wBitsPerSample / 8));
        format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;

        if (waveOutOpen(&device, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(event), 0, CALLBACK_EVENT) !=
            MMSYSERR_NOERROR) {
            CloseHandle(event);
            event = nullptr;
            return false;
        }

        for (std::size_t i = 0; i < kBufferCount; ++i) {
            buffers[i].fill(0);
            headers[i] = {};
            headers[i].lpData = reinterpret_cast<LPSTR>(buffers[i].data());
            headers[i].dwBufferLength = static_cast<DWORD>(kBytesPerBuffer);
            if (waveOutPrepareHeader(device, &headers[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
                close();
                return false;
            }
            headers[i].dwFlags |= WHDR_DONE;
        }

        worker = std::thread([this]() { run(); });
        return true;
    }

    void close() {
        std::call_once(closing, [this]() {
            stop_flag.store(true, std::memory_order_release);
            if (event)
                SetEvent(event);
            if (worker.joinable())
                worker.join();
            if (device) {
                waveOutReset(device);
                for (auto &hdr : headers) {
                    if (hdr.dwFlags & WHDR_PREPARED)
                        waveOutUnprepareHeader(device, &hdr, sizeof(WAVEHDR));
                }
                waveOutClose(device);
                device = nullptr;
            }
            if (event) {
                CloseHandle(event);
                event = nullptr;
            }
        });
    }

    void lock() {
        callback_mutex.lock();
    }

    void unlock() {
        callback_mutex.unlock();
    }

  private:
    void run() {
        while (!stop_flag.load(std::memory_order_acquire)) {
            bool queued_any = false;
            for (std::size_t i = 0; i < kBufferCount; ++i) {
                if ((headers[i].dwFlags & WHDR_DONE) == 0)
                    continue;
                if (stop_flag.load(std::memory_order_acquire))
                    break;
                {
                    std::lock_guard<std::mutex> guard(callback_mutex);
                    mix(context, buffers[i].data(), kBytesPerBuffer);
                }
                headers[i].dwFlags &= ~WHDR_DONE;
                if (waveOutWrite(device, &headers[i], sizeof(WAVEHDR)) == MMSYSERR_NOERROR)
                    queued_any = true;
            }
            if (!queued_any && !stop_flag.load(std::memory_order_acquire))
                WaitForSingleObject(event, 20);
        }
    }

    PcmMix mix{};
    void *context{};
    HWAVEOUT device{};
    HANDLE event{};
    std::array<WAVEHDR, kBufferCount> headers{};
    std::array<std::array<std::uint8_t, kBytesPerBuffer>, kBufferCount> buffers{};
    std::thread worker;
    std::atomic<bool> stop_flag{false};
    std::mutex callback_mutex;
    std::once_flag closing;
};

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix)
        return {};
    try {
        auto output = std::make_shared<PcmOutput>(mix, context);
        return output->start() ? output : PcmHandle{};
    } catch (const std::bad_alloc &) {
        return {};
    }
}

void pcm_close(const PcmHandle &output) {
    if (output)
        output->close();
}

void pcm_lock(const PcmHandle &output) {
    if (output)
        output->lock();
}

void pcm_unlock(const PcmHandle &output) {
    if (output)
        output->unlock();
}
