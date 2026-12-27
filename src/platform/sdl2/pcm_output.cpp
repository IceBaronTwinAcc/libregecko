#include "../pcm_output.h"
#include "../pcm_output_state.h"

#include <SDL.h>
#include <cstdio>
#include <new>
#include <vector>

namespace {
std::mutex outputs_mutex;
std::vector<std::weak_ptr<PcmOutput>> outputs;

class SdlPcmOutput final : public PcmOutput {
  public:
    using PcmOutput::PcmOutput;
    ~SdlPcmOutput() override {
        close();
    }

    bool start() {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            std::fprintf(stderr, "GEX audio initialization failed: %s\n", SDL_GetError());
            return false;
        }
        initialized = true;

        SDL_AudioSpec desired{};
        desired.freq = pcm_output_rate;
        desired.format = AUDIO_S16SYS;
        desired.channels = 2;
#ifdef __EMSCRIPTEN__
        desired.samples = 1024;
#else
        desired.samples = 512;
#endif
        desired.callback = fill;
        desired.userdata = this;
        id = SDL_OpenAudioDevice(nullptr, 0, &desired, nullptr, 0);
        if (!id) {
            std::fprintf(stderr, "GEX audio device open failed: %s\n", SDL_GetError());
            return false;
        }
        SDL_PauseAudioDevice(id, 0);
        return true;
    }

  private:
    void set_backend_active(bool active) override {
        if (id)
            SDL_PauseAudioDevice(id, active ? 0 : 1);
    }

    static void SDLCALL fill(void *userdata, Uint8 *stream, int bytes) {
        static_cast<SdlPcmOutput *>(userdata)->render(stream, bytes);
    }

    void stop_backend() override {
        if (id)
            SDL_CloseAudioDevice(id);
        if (initialized)
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }

    SDL_AudioDeviceID id{};
    bool initialized{};
};

} // namespace

PcmHandle pcm_open(PcmMix mix, void *context) {
    if (!mix)
        return {};
    try {
        auto output = std::make_shared<SdlPcmOutput>(mix, context);
        if (!output->start())
            return {};
        const std::lock_guard<std::mutex> guard(outputs_mutex);
        outputs.emplace_back(output);
        return output;
    } catch (const std::bad_alloc &) {
        return {};
    }
}

void pcm_poll_idle() {
    std::size_t index = 0;
    for (;;) {
        PcmHandle output;
        {
            const std::lock_guard<std::mutex> guard(outputs_mutex);
            if (index >= outputs.size())
                return;
            output = outputs[index].lock();
            if (output)
                ++index;
            else
                outputs.erase(outputs.begin() + index);
        }
        if (output)
            output->refresh_activity();
    }
}
