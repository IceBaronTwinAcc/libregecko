#include "gex/platform/audio.h"
#include "gex/game/level_directory.h"
#include "gex/game/level_api.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/sound_bank.h"
#include "gex/engine/sound_worker.h"
#include "gex/game/string_resources.h"
#include "gex/platform/video.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

struct GXObject;

extern "C" {
int GameMain(int skipIntro);
void SND_Destroy();
extern int gGameFrameCounter;
extern int gGameLevelFlowState;
extern GXObject *gPlayerObject;
extern AudioDevice *gAudioDevice;
extern AudioBuffer *gVoiceEffectBuffer, *music_stream_audio_buffer;
extern void *gMusicStreamFileHandle;
extern int gMusicStreamReady;
}

namespace {
class BootWindow final : public gex::VideoWindow {
  public:
    explicit BootWindow(void *handle) : handle(handle) {}
    static constexpr int title_level = 63;
    static constexpr int hub_level = 55;
    static constexpr unsigned frame_limit = 600;
    static constexpr unsigned hub_frame_limit = 12;

    bool present(gex::FrameView frame) override {
        ++frames;
        {
            const gex::AudioStreamGuard lock;
            worker_started |= gMusicStreamReady != 0;
            voice_seen |= playing(gVoiceEffectBuffer);
            music_seen |= playing(music_stream_audio_buffer);
        }
        if (!frame.pixels || frame.width < width || frame.pitch < frame.width)
            return false;
        last_width = frame.width;
        if (gGameLevelFlowState != 1 || !gBlockAnims || !gGameFrameCounter)
            return true;
        if (gCurrentLevelIndex == title_level)
            ++title_frames;
        if (gCurrentLevelIndex == hub_level && gPlayerObject) {
            ++hub_frames;
            for (int y = 0; y < height && !painted_hub; ++y)
                for (int x = 0; x < frame.width; ++x)
                    if (frame.pixels[y * frame.pitch + x] & 0x7fff) {
                        painted_hub = true;
                        break;
                    }
        }
        return true;
    }

    bool pump() override {
        return frames < frame_limit && hub_frames < hub_frame_limit;
    }
    void *native_handle() const override {
        return handle;
    }

    gex::InputFrame read_actions(bool sample_primary) override {
        gex::InputFrame frame{};
        if (sample_primary && gCurrentLevelIndex == title_level && title_frames >= 50 && title_frames % 4 < 2)
            frame.primary = gex::action(gex::Action::Jump);
        return frame;
    }

    unsigned frames = 0;
    unsigned title_frames = 0;
    unsigned hub_frames = 0;
    int last_width = 0;
    bool painted_hub = false;
    bool worker_started = false, voice_seen = false, music_seen = false;

  private:
    static bool playing(AudioBuffer *buffer) {
        uint32_t status;
        return buffer && !audio_status(buffer, &status) && (status & audio_playing);
    }

    void *handle;
};
} // namespace

int main(int argc, char **argv) {
    const bool silent_arg = argc == 6 && std::strcmp(argv[5], "--silent") == 0;
    if (argc != 5 && !silent_arg) {
        std::fputs("usage: gex_boot_test STRINGS LEVEL_DIRECTORY DEMO_SEQUENCE SOUND_SIZES [--silent]\n", stderr);
        return 2;
    }
    const char *silent_env = std::getenv("GEX_BOOT_SILENT");
    const bool silent = silent_arg || (silent_env && std::strcmp(silent_env, "1") == 0);
    if (!gex::load_retail_strings(argv[1]) || !gex::load_retail_level_data(argv[2]) ||
        !gex::load_retail_demo_sequence(argv[3]) || !gex::load_retail_sound_sizes(argv[4]))
        return 1;

    if (!gex::open_sound_bank()) {
        std::fputs("GEX sound bank failed to load\n", stderr);
        return 1;
    }

    void *handle = nullptr;
#ifdef _WIN32
    std::unique_ptr<gex::VideoWindow> native_window;
    if (!silent) {
        native_window = gex::VideoWindow::create();
        if (!native_window) {
            SND_Destroy();
            return 1;
        }
        handle = native_window->native_handle();
    }
#endif
    const int configured_width = gex_renderer_configured_width(0, 0);
    gex_renderer_set_viewport_width(configured_width);
    BootWindow window(handle);
    gex::bind_video_window(&window);
    gex::set_sound_worker_enabled(!silent);
    const int result = GameMain(1);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    const bool wide_ok = window.last_width == configured_width;
    if (result != 0 || window.hub_frames < BootWindow::hub_frame_limit || !window.painted_hub || !wide_ok ||
        nFileHandles != 0 || window.worker_started == silent ||
        (!silent && (!window.voice_seen || !window.music_seen)) || gAudioDevice || gVoiceEffectBuffer ||
        music_stream_audio_buffer || gMusicStreamFileHandle || gMusicStreamReady) {
        std::fprintf(stderr,
                     "GEX startup: status %d, frames %u, title %u, hub %u, width %d (cfg %d), painted %d, open files %u\n",
                     result, window.frames, window.title_frames, window.hub_frames, window.last_width,
                     configured_width, window.painted_hub, nFileHandles);
        std::fprintf(stderr, "Audio: worker %d, voice %d, music %d\n", window.worker_started, window.voice_seen,
                     window.music_seen);
        return 1;
    }
    return 0;
}
