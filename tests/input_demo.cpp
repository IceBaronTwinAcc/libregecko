#include "gex/platform/input_demo.h"
#include "gex/platform/video.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/audio_api.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace {
class FixtureWindow final : public gex::VideoWindow {
  public:
    bool pump() override {
        return true;
    }
    bool present(gex::FrameView) override {
        return true;
    }
};

class FixtureInput final : public gex::InputBackend {
  public:
    gex::InputFrame poll(bool) override {
        ++polls;
        gGraphicsRedrawRequested = 1;
        gMusicPlaybackPaused = 1;
        return {0x24, 4, 'x', gex::MenuDirection::Left, true};
    }
    unsigned polls{};
};

std::vector<unsigned char> read_file(const char *path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

bool same(const gex::InputFrame &a, const gex::InputFrame &b) {
    return a.primary == b.primary && a.secondary == b.secondary && a.character == b.character &&
           a.direction == b.direction && a.focused == b.focused;
}

void reset() {
    gGameMainLoopState = gGraphicsRedrawRequested = gMusicPlaybackPaused = 0;
    gCurrentLevelIndex = 2;
    gGameFrameCounter = 4;
}
} // namespace

int main(int argc, char **argv) {
    const auto *save_path = std::getenv("GEX_SAVE_PATH");
    const auto *settings_path = std::getenv("GEX_SETTINGS_PATH");
    if (argc != 2 || !save_path || !settings_path)
        return 2;
    const char *path = argv[1];
    const std::string bad_path = std::string(path) + ".bad";
    const std::array<unsigned char, 5> save{0x80, 0x11, 0, 0xff, 0x42};
    const std::array<unsigned char, 3> settings{0x24, 0x81, 0};
    bool ok = gex_platform_save_write(save.data(), save.size()) &&
              gex_platform_settings_write(settings.data(), settings.size());
    FixtureWindow window;
    FixtureInput input;
    gex::bind_video_window(&window);
    gex::bind_input_backend(&input);
    GXObject player{};
    player.gob_xpos = -65536;
    player.gob_ypos = 0x12345678;
    gPlayerObject = &player;
    reset();
    ok &= gex::demo::start_recording(path, true);
    ok &= gex::demo::set_recording_width(398);
    gex::InputFrame recorded[2]{};
    gex_read_actions(&recorded[0], true);
    ++gGameFrameCounter;
    gex_read_actions(&recorded[1], false);
    ok &= input.polls == 2 && gex::demo::finish();

    reset();
    ok &= gex::demo::start_playback(path) && gex::demo::skip_intro() && gex::demo::width() == 398;
    std::array<unsigned char, 16> buffer{};
    std::size_t count{};
    ok &= gex_platform_save_read(buffer.data(), buffer.size(), &count) && count == save.size() &&
          std::memcmp(buffer.data(), save.data(), save.size()) == 0;
    ok &= gex_platform_settings_read(buffer.data(), buffer.size(), &count) && count == settings.size() &&
          std::memcmp(buffer.data(), settings.data(), settings.size()) == 0;
    ok &= gex_platform_save_write(settings.data(), settings.size());
    ok &= gex_platform_settings_write(save.data(), save.size());
    ok &= read_file(save_path) == std::vector<unsigned char>(save.begin(), save.end());
    ok &= read_file(settings_path) == std::vector<unsigned char>(settings.begin(), settings.end());
    for (unsigned i = 0; i < 2; ++i) {
        gex::InputFrame frame{};
        gex_read_actions(&frame, i == 0);
        ok &= same(frame, recorded[i]) && gGraphicsRedrawRequested == 1 && gMusicPlaybackPaused == 1;
        ++gGameFrameCounter;
    }
    ok &= input.polls == 2 && gex::demo::finish();

    reset();
    ok &= gex::demo::start_playback(path);
    ++player.gob_xpos;
    gex::InputFrame frame{};
    ok &= !gex::demo::replay_poll(frame, true) && !frame.focused && !gex::demo::finish();
    --player.gob_xpos;
    reset();
    ok &= gex::demo::start_playback(path);
    ok &= !gex::demo::replay_poll(frame, false) && !gex::demo::finish();

    const auto original = read_file(path);
    for (unsigned corruption = 0; corruption < 3; ++corruption) {
        auto bytes = original;
        if (corruption == 0)
            bytes.pop_back();
        else if (corruption == 1)
            bytes[32 + save.size() + settings.size() + 13 * 4] = 0xff;
        else
            bytes[bytes.size() - 92 + 12] ^= 1;
        {
            std::ofstream output(bad_path, std::ios::binary);
            output.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
        reset();
        ok &= gex::demo::start_playback(bad_path.c_str());
        const bool first = gex::demo::replay_poll(frame, true);
        if (corruption == 1)
            ok &= !first;
        else {
            ok &= first;
            ++gGameFrameCounter;
            ok &= gex::demo::replay_poll(frame, false);
        }
        ok &= !gex::demo::finish();
    }

    gex::bind_input_backend(nullptr);
    gex::bind_video_window(nullptr);
    gPlayerObject = nullptr;
    for (const auto &name : {std::string(path), bad_path, std::string(save_path), std::string(settings_path)})
        std::filesystem::remove(name);
    std::puts(ok ? "Input demo recording/replay: PASS" : "Input demo recording/replay: FAIL");
    return ok ? 0 : 1;
}
