#include "gex/platform/audio.h"
#include "gex/game/level_directory.h"
#include "gex/game/level_api.h"
#include "gex/game/retail_data.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/sound_bank.h"
#include "gex/engine/sound_worker.h"
#include "gex/game/string_resources.h"
#include "gex/game/globals.h"
#include "gex/game/password.h"
#include "gex/game/player_api.h"
#include "gex/game/save.h"
#include "gex/platform/video.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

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
constexpr char hub_password[] = "ZXXZKHVD";
constexpr int fixture_bonus_mask = 0x15;

bool seed_save_menu() {
    // Reference outputs from the original PC encoder for this progress at each start level.
    constexpr struct {
        int level;
        const char *password;
    } vectors[]{{49, "TVXFKHVD"}, {50, "PVXCKHVD"}, {51, "CXXLKHVD"},  {54, "XVXHKHVD"},
                {52, "RXXTKHVD"}, {53, "LXXRKHVD"}, {55, hub_password}};
    gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[0])] = 3;
    gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[1])] = 1;
    for (const auto &vector : vectors) {
        char code[gex::password_length + 1]{};
        gex::encode_password(code, vector.level, gLevelRemoteCollectionFlags, gLevelRemoteDiscoveryFlags,
                             fixture_bonus_mask);
        if (std::strcmp(code, vector.password) != 0 || !PasswordIsValid(vector.password)) {
            std::fprintf(stderr, "PC password mismatch for level %d: %s\n", vector.level, code);
            return false;
        }
    }
    std::array<unsigned char, GEX_SAVE_FLAG_ARRAY_SIZE> collection{}, discovery{};
    for (int i = 0; i < 3; ++i)
        collection[static_cast<unsigned char>(gRemoteLevelObjectId[i])] = 3;
    discovery[static_cast<unsigned char>(gRemoteObjectId[9])] = 2;
    discovery[static_cast<unsigned char>(gMenuPasswordDecodedBytes[1])] = 2;
    collection[8] = 3;
    char mixed[gex::password_length + 1]{};
    gex::encode_password(mixed, 52, collection.data(), discovery.data(), 0x1a);
    if (std::strcmp(mixed, "YTHTDKKH") != 0 || !PasswordIsValid(mixed) || PasswordIsValid("ZXXZKHV") ||
        PasswordIsValid("ZXXZKHVA") || PasswordIsValid("ZXXZKHVDD") || PasswordIsValid("XXXZKHVD")) {
        std::fprintf(stderr, "PC password encoding or validation mismatch: %s\n", mixed);
        return false;
    }
    gCurrentLevelIndex = 55;
    gPlayerBonusRemoteCollectionMask = fixture_bonus_mask;
    if (!gex_save_commit_slot(0))
        return false;
    gPlayerBonusRemoteCollectionMask = 0;
    gex_save_set_active_slot(-1);
    char code[gex::password_length + 1]{};
    return gex_save_export_password(0, code) && std::strcmp(code, hub_password) == 0 &&
           gex_save_get_active_slot() == -1 && gPlayerBonusRemoteCollectionMask == 0;
}

bool capture(const char *dir, const char *name, gex::FrameView frame) {
    if (!dir)
        return true;
    const auto path = std::filesystem::path(dir) / name;
    auto *file = std::fopen(path.string().c_str(), "wb");
    if (!file)
        return false;
    std::fprintf(file, "P6\n%d %d\n255\n", frame.width, gex::VideoWindow::height);
    for (int y = 0; y < gex::VideoWindow::height; ++y) {
        for (int x = 0; x < frame.width; ++x) {
            const auto rgb = gex::frame_rgb(frame.pixels[y * frame.pitch + x]);
            const unsigned char pixel[]{static_cast<unsigned char>(rgb >> 16), static_cast<unsigned char>(rgb >> 8),
                                        static_cast<unsigned char>(rgb)};
            std::fwrite(pixel, 1, sizeof(pixel), file);
        }
    }
    const bool wrote = !std::ferror(file);
    return std::fclose(file) == 0 && wrote;
}

struct MenuStep {
    unsigned char key;
    const char *snapshot{};
};
constexpr unsigned char left = 0x25, up = 0x26, right = 0x27, down = 0x28, cancel = 0x1b, confirm = '\r';
constexpr MenuStep menu_steps[]{
    {down, "slots.ppm"},
    {right},
    {down},
    {confirm},
    {cancel, "export.ppm"},
    {left},
    {confirm},
    {right},
    {confirm, "copy.ppm"},
    {down},
    {confirm},
    {cancel, "erase.ppm"},
    {confirm},
    {confirm},
    {right},
    {up},
    {up},
    {confirm},
    {'A', "entry.ppm"},
    {confirm},
    {left, "invalid.ppm"},
    {hub_password[0]},
    {hub_password[1]},
    {hub_password[2]},
    {hub_password[3]},
    {hub_password[4]},
    {hub_password[5]},
    {hub_password[6]},
    {hub_password[7]},
    {confirm, "import.ppm"},
};

class BootWindow final : public gex::VideoWindow {
  public:
    BootWindow(void *handle, bool exercise_menu)
        : handle(handle), exercise_menu(exercise_menu),
          capture_dir(exercise_menu ? std::getenv("GEX_BOOT_CAPTURE_DIR") : nullptr) {}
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
        if (exercise_menu && gCurrentLevelIndex == title_level)
            inspect_menu(frame);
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
        if (menu_seen && gCurrentLevelIndex == title_level) {
            if (step < sizeof(menu_steps) / sizeof(*menu_steps) && frames >= next_input) {
                frame.character = menu_steps[step++].key;
                if (frame.character == 'X')
                    frame.secondary = gex::action(gex::Action::Jump);
                next_input = frames + 6;
            }
            return frame;
        }
        if (sample_primary && gCurrentLevelIndex == title_level && title_frames >= 50 && frames % 4 < 2)
            frame.primary = gex::action(gex::Action::Jump);
        return frame;
    }

    unsigned frames = 0;
    unsigned title_frames = 0;
    unsigned hub_frames = 0;
    int last_width = 0;
    bool painted_hub = false;
    bool worker_started = false, voice_seen = false, music_seen = false;

    bool menu_ok() const {
        GexSaveSlotSummary source{}, destination{};
        return menu_seen && static_animated && step == sizeof(menu_steps) / sizeof(*menu_steps) && captured_ok &&
               gex_save_get_slot_summary(0, &source) && !source.occupied &&
               gex_save_get_slot_summary(2, &destination) && destination.occupied && destination.levels_cleared == 1 &&
               gex_save_get_active_slot() == -1 && gPlayerBonusRemoteCollectionMask == fixture_bonus_mask &&
               gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[0])] == 3 &&
               gLevelRemoteCollectionFlags[static_cast<unsigned char>(gRemoteObjectId[1])] == 1;
    }

    unsigned step = 0;
    bool menu_seen = false;
    bool static_animated = false;

  private:
    void inspect_menu(gex::FrameView frame) {
        if (!menu_seen) {
            const int center_offset = (frame.width - width) / 2;
            const auto *row = frame.pixels + 25 * frame.pitch + center_offset;
            if (!row[112] || row[112] != row[113] || row[112] != row[212] || row[112] == row[12] ||
                row[112] == row[120])
                return;
            menu_seen = true;
            next_input = frames + 24;
        }
        if (step == 0 && frames + 6 >= next_input) {
            const auto *background = frame.pixels + 210 * frame.pitch;
            unsigned signature = 0;
            bool patterned = false;
            for (int x = 0; x < frame.width; ++x) {
                patterned |= background[x] != background[0];
                signature = signature * 31 + background[x];
            }
            if (patterned) {
                static_animated |= sampled_static && last_static != signature;
                last_static = signature;
                sampled_static = true;
            }
        }
        if (step < sizeof(menu_steps) / sizeof(*menu_steps) && frames == next_input - 1)
            if (const auto *name = menu_steps[step].snapshot)
                captured_ok &= capture(capture_dir, name, frame);
    }

    static bool playing(AudioBuffer *buffer) {
        uint32_t status;
        return buffer && !audio_status(buffer, &status) && (status & audio_playing);
    }

    void *handle;
    bool exercise_menu;
    const char *capture_dir;
    unsigned next_input = 0;
    unsigned last_static = 0;
    bool sampled_static = false;
    bool captured_ok = true;
};
} // namespace

int main(int argc, char **argv) {
    const bool save_menu = argc == 3 && std::strcmp(argv[2], "--save-menu") == 0;
    const bool exe_mode = argc == 2 || save_menu || (argc == 3 && std::strcmp(argv[2], "--silent") == 0);
    if (!exe_mode) {
        std::fputs("usage: gex_boot_test GEX.exe [--silent|--save-menu]\n", stderr);
        return 2;
    }
    const char *silent_env = std::getenv("GEX_BOOT_SILENT");
    const bool silent = argc == 3 || (silent_env && std::strcmp(silent_env, "1") == 0);
    if (!gex::load_retail_data_from_exe(argv[1]))
        return 1;
    if (save_menu) {
        const auto *path = std::getenv("GEX_SAVE_PATH");
        if (!path || !*path || std::filesystem::exists(path) || !seed_save_menu()) {
            std::fputs("Save-menu fixture needs an unused GEX_SAVE_PATH and valid PC password vectors\n", stderr);
            return 1;
        }
    }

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
    BootWindow window(handle, save_menu);
    gex::bind_video_window(&window);
    gex::set_sound_worker_enabled(!silent);
    const int result = GameMain(1);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    if (save_menu && !window.menu_ok()) {
        std::fprintf(stderr,
                     "Save-menu fixture: menu seen %d, animated static %d, input step %u, active slot %d, bonus mask "
                     "%d, frames %u, title "
                     "%u, hub %u\n",
                     window.menu_seen, window.static_animated, window.step, gex_save_get_active_slot(),
                     gPlayerBonusRemoteCollectionMask, window.frames, window.title_frames, window.hub_frames);
        return 1;
    }
    const bool wide_ok = window.last_width == configured_width;
    if (result != 0 || window.hub_frames < BootWindow::hub_frame_limit || !window.painted_hub || !wide_ok ||
        nFileHandles != 0 || window.worker_started == silent ||
        (!silent && (!window.voice_seen || !window.music_seen)) || gAudioDevice || gVoiceEffectBuffer ||
        music_stream_audio_buffer || gMusicStreamFileHandle || gMusicStreamReady) {
        std::fprintf(
            stderr,
            "GEX startup: status %d, frames %u, title %u, hub %u, width %d (cfg %d), painted %d, open files %u\n",
            result, window.frames, window.title_frames, window.hub_frames, window.last_width, configured_width,
            window.painted_hub, nFileHandles);
        std::fprintf(stderr, "Audio: worker %d, voice %d, music %d\n", window.worker_started, window.voice_seen,
                     window.music_seen);
        return 1;
    }
    return 0;
}
