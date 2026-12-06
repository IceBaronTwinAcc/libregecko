#include "../pcm_output.h"
#include "../pcm_output_state.h"

#include <SDL.h>
#include <cstdio>
#include <new>

namespace {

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
        return output->start() ? output : PcmHandle{};
    } catch (const std::bad_alloc &) {
        return {};
    }
}
