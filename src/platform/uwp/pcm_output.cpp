#include "../pcm_output.h"
#include "../pcm_output_state.h"

#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace {

// KSDATAFORMAT_SUBTYPE_IEEE_FLOAT: 00000003-0000-0010-8000-00aa00389b71
const GUID kSubtypeIeeeFloat = {
    0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

// KSDATAFORMAT_SUBTYPE_PCM: 00000001-0000-0010-8000-00aa00389b71
const GUID kSubtypePcm = {
    0x00000001, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};

// DEVINTERFACE_AUDIO_RENDER: E6327CAD-DCEC-4949-AE8A-991E976A79D2
const wchar_t kAudioRenderInterface[] = L"{e6327cad-dcec-4949-ae8a-991e976a79d2}";

class AudioActivationHandler final : public IActivateAudioInterfaceCompletionHandler, public IAgileObject {
  public:
    AudioActivationHandler() {
        done_event_ = CreateEventExW(nullptr, nullptr, 0, EVENT_ALL_ACCESS);
    }
    ~AudioActivationHandler() {
        if (client_)
            client_->Release();
        if (done_event_)
            CloseHandle(done_event_);
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++ref_count_;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG n = --ref_count_;
        if (n == 0)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv)
            return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(IActivateAudioInterfaceCompletionHandler)) {
            *ppv = static_cast<IActivateAudioInterfaceCompletionHandler *>(this);
            AddRef();
            return S_OK;
        }
        if (riid == __uuidof(IAgileObject)) {
            *ppv = static_cast<IAgileObject *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE ActivateCompleted(IActivateAudioInterfaceAsyncOperation *op) override {
        HRESULT hr_act = E_FAIL;
        IUnknown *unk = nullptr;
        if (op && SUCCEEDED(op->GetActivateResult(&hr_act, &unk)) && SUCCEEDED(hr_act) && unk) {
            unk->QueryInterface(__uuidof(IAudioClient), reinterpret_cast<void **>(&client_));
            unk->Release();
        }
        if (done_event_)
            SetEvent(done_event_);
        return S_OK;
    }

    IAudioClient *wait_for_client() {
        if (done_event_)
            WaitForSingleObjectEx(done_event_, 5000, FALSE);
        IAudioClient *out = client_;
        client_ = nullptr;
        return out;
    }

  private:
    std::atomic<ULONG> ref_count_{1};
    HANDLE done_event_{};
    IAudioClient *client_{};
};

class WasapiPcmOutput final : public PcmOutput {
  public:
    using PcmOutput::PcmOutput;

    ~WasapiPcmOutput() override {
        close();
        if (client_)
            client_->Stop();
        if (render_client_)
            render_client_->Release();
        if (client_)
            client_->Release();
        if (buffer_event_)
            CloseHandle(buffer_event_);
    }

    bool start() {
        auto *handler = new AudioActivationHandler();
        IActivateAudioInterfaceAsyncOperation *op = nullptr;
        HRESULT hr = ActivateAudioInterfaceAsync(kAudioRenderInterface, __uuidof(IAudioClient), nullptr, handler, &op);
        if (FAILED(hr)) {
            handler->Release();
            return false;
        }
        if (op)
            op->Release();

        client_ = handler->wait_for_client();
        handler->Release();
        if (!client_)
            return false;

        WAVEFORMATEX *wfx = nullptr;
        if (FAILED(client_->GetMixFormat(&wfx)) || !wfx)
            return false;

        sample_rate_ = wfx->nSamplesPerSec ? wfx->nSamplesPerSec : 48000;
        channels_ = wfx->nChannels ? wfx->nChannels : 2;
        bits_per_sample_ = wfx->wBitsPerSample ? wfx->wBitsPerSample : 32;
        if (wfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
            is_float_ = true;
        } else if (wfx->wFormatTag == WAVE_FORMAT_PCM) {
            is_float_ = false;
        } else if (wfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE && wfx->cbSize >= 22) {
            const auto *ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE *>(wfx);
            is_float_ = (IsEqualGUID(ext->SubFormat, kSubtypeIeeeFloat) != FALSE);
            if (!is_float_ && !IsEqualGUID(ext->SubFormat, kSubtypePcm)) {
                CoTaskMemFree(wfx);
                return false;
            }
        }

        // 40 ms shared-mode event-driven buffer.
        const REFERENCE_TIME buffer_duration = 400000;
        buffer_event_ = CreateEventExW(nullptr, nullptr, 0, EVENT_ALL_ACCESS);
        hr = client_->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, buffer_duration, 0, wfx,
                                 nullptr);
        CoTaskMemFree(wfx);
        if (FAILED(hr))
            return false;

        if (buffer_event_ && FAILED(client_->SetEventHandle(buffer_event_))) {
            CloseHandle(buffer_event_);
            buffer_event_ = nullptr;
        }

        if (FAILED(client_->GetBufferSize(&buffer_frames_)) || buffer_frames_ == 0)
            return false;

        if (FAILED(client_->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void **>(&render_client_))) ||
            !render_client_) {
            return false;
        }

        if (FAILED(client_->Start()))
            return false;

        worker_ = CreateThread(nullptr, 0, &WasapiPcmOutput::thread_entry, this, 0, nullptr);
        return worker_ != nullptr;
    }

  private:
    static DWORD WINAPI thread_entry(LPVOID param) {
        static_cast<WasapiPcmOutput *>(param)->run_loop();
        return 0;
    }

    void stop_backend() override {
        stop_.store(true, std::memory_order_release);
        if (buffer_event_)
            SetEvent(buffer_event_);
        if (worker_) {
            WaitForSingleObjectEx(worker_, INFINITE, FALSE);
            CloseHandle(worker_);
            worker_ = nullptr;
        }
        if (client_)
            client_->Stop();
    }

    void run_loop() {
        // PcmOutput::render() produces 22050 Hz 16-bit signed stereo PCM.
        std::vector<std::int16_t> src_buf(4096);
        std::int16_t prev_l = 0;
        std::int16_t prev_r = 0;
        double src_phase = 0.0;
        const double step = static_cast<double>(pcm_output_rate) / static_cast<double>(sample_rate_);

        while (!stop_.load(std::memory_order_acquire)) {
            if (buffer_event_) {
                WaitForSingleObjectEx(buffer_event_, 20, FALSE);
            } else {
                Sleep(5);
            }
            if (stop_.load(std::memory_order_acquire))
                break;

            UINT32 padding = 0;
            if (FAILED(client_->GetCurrentPadding(&padding)))
                break;
            const UINT32 avail = (padding < buffer_frames_) ? (buffer_frames_ - padding) : 0;
            if (avail == 0)
                continue;

            BYTE *dst = nullptr;
            if (FAILED(render_client_->GetBuffer(avail, &dst)) || !dst)
                continue;

            const double end_pos = src_phase + static_cast<double>(avail) * step;
            const std::size_t consume = static_cast<std::size_t>(std::floor(end_pos));
            if (src_buf.size() < (consume + 1) * 2)
                src_buf.resize((consume + 1) * 2);
            src_buf[0] = prev_l;
            src_buf[1] = prev_r;

            if (consume > 0) {
                render(reinterpret_cast<std::uint8_t *>(src_buf.data() + 2), consume * 2 * sizeof(std::int16_t));
            }

            double pos = src_phase;
            for (UINT32 i = 0; i < avail; ++i) {
                const std::size_t idx = static_cast<std::size_t>(pos);
                const double frac = pos - static_cast<double>(idx);
                const std::size_t i0 = std::min(idx, consume);
                const std::size_t i1 = std::min(idx + 1, consume);
                const double l = (static_cast<double>(src_buf[i0 * 2]) * (1.0 - frac) +
                                  static_cast<double>(src_buf[i1 * 2]) * frac) /
                                 32768.0;
                const double r = (static_cast<double>(src_buf[i0 * 2 + 1]) * (1.0 - frac) +
                                  static_cast<double>(src_buf[i1 * 2 + 1]) * frac) /
                                 32768.0;

                if (is_float_ && bits_per_sample_ == 32) {
                    float *f = reinterpret_cast<float *>(dst) + static_cast<std::size_t>(i) * channels_;
                    if (channels_ >= 2) {
                        f[0] = static_cast<float>(l);
                        f[1] = static_cast<float>(r);
                        for (UINT16 c = 2; c < channels_; ++c)
                            f[c] = 0.0f;
                    } else {
                        f[0] = static_cast<float>((l + r) * 0.5);
                    }
                } else if (!is_float_ && bits_per_sample_ == 16) {
                    std::int16_t *p = reinterpret_cast<std::int16_t *>(dst) + static_cast<std::size_t>(i) * channels_;
                    const std::int16_t vl = static_cast<std::int16_t>(std::clamp(l, -1.0, 1.0) * 32767.0);
                    const std::int16_t vr = static_cast<std::int16_t>(std::clamp(r, -1.0, 1.0) * 32767.0);
                    if (channels_ >= 2) {
                        p[0] = vl;
                        p[1] = vr;
                        for (UINT16 c = 2; c < channels_; ++c)
                            p[c] = 0;
                    } else {
                        p[0] = static_cast<std::int16_t>((static_cast<int>(vl) + static_cast<int>(vr)) / 2);
                    }
                } else {
                    std::memset(dst + static_cast<std::size_t>(i) * channels_ * (bits_per_sample_ / 8), 0,
                                static_cast<std::size_t>(channels_) * (bits_per_sample_ / 8));
                }
                pos += step;
            }
            prev_l = src_buf[consume * 2];
            prev_r = src_buf[consume * 2 + 1];
            src_phase = end_pos - static_cast<double>(consume);

            render_client_->ReleaseBuffer(avail, 0);
        }
    }

    std::atomic<bool> stop_{false};
    HANDLE worker_{};
    IAudioClient *client_{};
    IAudioRenderClient *render_client_{};
    HANDLE buffer_event_{};
    UINT32 buffer_frames_{};
    UINT32 sample_rate_{48000};
    UINT16 channels_{2};
    UINT16 bits_per_sample_{32};
    bool is_float_{true};
};

} // namespace

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix)
        return {};
    auto out = std::make_shared<WasapiPcmOutput>(mix, context);
    if (!out->start())
        return {};
    return out;
}
