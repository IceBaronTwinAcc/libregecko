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
#include "gex/game/pause_menu.h"
#include "gex/game/password.h"
#include "gex/game/player_api.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "gex/game/input_record.h"
#include "gex/platform/input_demo.h"
#include "gex/game/object.h"
#include "gex/platform/video.h"
#include "../src/platform/gamepad.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>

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

enum class PauseFade { None, Entry, Menu, Resume, Leave };

class DemoWindow final : public gex::VideoWindow {
  public:
    DemoWindow() {
        if (const auto *interval = std::getenv("GEX_DEMO_TRACE_INTERVAL"))
            trace_interval = std::max(1, std::atoi(interval));
        capture_directory = std::getenv("GEX_DEMO_CAPTURE_DIR");
    }

    bool pump() override {
        return completed != 7 && frames < 60000;
    }

    bool present(gex::FrameView frame) override {
        ++frames;
        if (!frame.pixels || frame.width < width || frame.pitch < frame.width)
            return false;
        if (!gDemoShowing || !gInputRecords || !gInputRecords->playback.playing) {
            if (active >= 0) {
                const bool playback_ended = gDemoShowing && gInputRecords && !gInputRecords->playback.playing;
                failed |= !playback_ended && last_hp > 0;
                std::printf("NATIVE DEMO END %d frame=%d reason=%s\n", active, gGameFrameCounter + 1,
                            playback_ended ? "playback-end"
                            : last_hp <= 0 ? "player-death"
                                           : "unexpected");
                completed |= 1u << active;
                active = last_checkpoint = -1;
            }
            return true;
        }
        active = gLevelStreamingRetryCount;
        last_hp = gPlayerHitPointCount;
        if (!(started & (1u << active))) {
            started |= 1u << active;
            std::printf("NATIVE DEMO START %d level=%d\n", active, gCurrentLevelIndex);
        }
        const int tick = gGameFrameCounter + 1;
        if (capture_directory && (tick == 5 || tick % 300 == 0)) {
            char name[64];
            std::snprintf(name, sizeof(name), "demo-%d-%05d.ppm", active, tick);
            failed |= !capture(capture_directory, name, frame);
        }
        if (gPlayerObject && tick % trace_interval == 0 && tick != last_checkpoint) {
            last_checkpoint = tick;
            std::printf("NATIVE DEMO CHECK {\"demo\":%d,\"level\":%d,\"frame\":%d,\"gob_xpos\":%d,"
                        "\"gob_ypos\":%d,\"gob_flags\":%u,\"gob_currentFrameGroup\":%d,"
                        "\"gob_xVel\":%d,\"gob_yVel\":%d,\"gob_currentFrameIndex\":%d,\"buttons\":%u,\"hp\":%d}\n",
                        active, gCurrentLevelIndex, tick, gPlayerObject->gob_xpos, gPlayerObject->gob_ypos,
                        gPlayerObject->gob_flags, gPlayerObject->gob_currentFrameGroup, gPlayerObject->gob_xVel,
                        gPlayerObject->gob_yVel, gPlayerObject->gob_currentFrameIndex, gInputActionBits,
                        gPlayerHitPointCount);
        }
        std::fflush(stdout);
        return true;
    }

    gex::InputFrame read_actions(bool) override {
        if (gCurrentLevelIndex == 63 && !gDemoShowing)
            gLevelMapSelectionInitialized = 900;
        return {};
    }

    bool passed() const {
        return started == 7 && completed == 7 && !failed;
    }

  private:
    const char *capture_directory{};
    unsigned frames{}, started{}, completed{};
    int active{-1}, last_checkpoint{-1}, trace_interval{300}, last_hp{};
    bool failed{};
};

struct MenuStep {
    unsigned char key;
    const char *snapshot{};
    PauseFade fade{};
};
constexpr unsigned char left = 0x25, up = 0x26, right = 0x27, down = 0x28, cancel = 0x1b, confirm = '\r';
constexpr unsigned char jump = 'X', lash = 'C';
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
constexpr unsigned first_video_scroll = 6; // Third Down keeps the still-visible selection near the center.
constexpr unsigned first_exit_prompt = 19;
constexpr MenuStep pause_steps[]{
    {down, "pause.ppm"},
    {jump, nullptr, PauseFade::Menu},
    {jump, "options.ppm", PauseFade::Menu},
    {down},
    {down},
    {down, "video-before-scroll.ppm"},
    {cancel, nullptr, PauseFade::Menu},
    {down},
    {down},
    {jump, nullptr, PauseFade::Menu},
    {down},
    {down},
    {down},
    {down},
    {jump},
    {lash, nullptr, PauseFade::Menu},
    {cancel, nullptr, PauseFade::Menu},
    {down},
    {jump, nullptr, PauseFade::Menu},
    {jump, "exit-title.ppm", PauseFade::Menu}, // Default Cancel returns to the pause menu.
    {down},
    {confirm, nullptr, PauseFade::Menu},
    {cancel, nullptr, PauseFade::Menu}, // Cancel Exit Game.
    {down},
    {cancel, nullptr, PauseFade::Resume}, // Escape resumes from the pause menu.
};
constexpr MenuStep title_steps[]{
    {up}, {up}, {confirm, nullptr, PauseFade::Menu}, {right}, {confirm, nullptr, PauseFade::Leave}};
constexpr MenuStep quit_steps[]{
    {up}, {confirm, nullptr, PauseFade::Menu}, {right, "exit-game.ppm"}, {jump, nullptr, PauseFade::Leave}};
constexpr MenuStep title_exit_steps[]{
    {up},
    {confirm},
    {confirm, "title-exit-default.ppm"}, // Default Cancel must return to the title menu.
    {confirm, "title-exit-cancelled.ppm"},
    {right},
    {cancel, "title-exit-selected.ppm"}, // Back cancels even with Exit selected.
    {confirm},
    {right},
    {confirm},
};

class BootWindow final : public gex::VideoWindow {
  public:
    BootWindow(void *handle, bool exercise_menu, bool exercise_pause, bool exercise_title_exit)
        : handle(handle), exercise_menu(exercise_menu), exercise_pause(exercise_pause),
          exercise_title_exit(exercise_title_exit),
          capture_dir(exercise_menu || exercise_pause || exercise_title_exit ? std::getenv("GEX_BOOT_CAPTURE_DIR")
                                                                             : nullptr) {}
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
        if (exercise_title_exit && gCurrentLevelIndex == title_level && title_exit_step < std::size(title_exit_steps) &&
            frames + 1 == next_input && title_exit_steps[title_exit_step].snapshot)
            captured_ok &= capture(capture_dir, title_exit_steps[title_exit_step].snapshot, frame);
        if (exercise_pause && !gex_pause_menu_active() && gGraphicsRedrawRequested == 1) {
            pause_background.resize(frame.width * height);
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < frame.width; ++x)
                    pause_background[y * frame.width + x] = frame.pixels[y * frame.pitch + x] & 0x7fffu;
        }
        if (exercise_pause && gex_pause_menu_active()) {
            constexpr int heading_top = 14, heading_bottom = 54;
            const bool intermediate = pause_tick == last_presented_pause_tick;
            last_presented_pause_tick = pause_tick;
            if (intermediate) {
                captured_ok &= gex_settings_framerate_60() != 0;
                if (pause_run == 1 && pause_step <= 1)
                    pause_root_interpolated = true;
                if (pause_run == 1 && pause_step == 3)
                    pause_options_interpolated = true;
                if (pause_run == 1 && pause_step == first_exit_prompt)
                    pause_confirm_interpolated = true;
            }
            if (pause_run == 1 && pause_step == first_video_scroll && scroll_frames < 6) {
                constexpr const char *names[]{"video-scroll-1.ppm", "video-scroll-2.ppm", "video-scroll-3.ppm",
                                              "video-scroll-4.ppm", "video-scroll-5.ppm", "video-scroll-6.ppm"};
                const int label_height = top_video_label_height(frame);
                if (scroll_frames < 2 && label_height >= 2 && label_height < full_video_label_height)
                    ++compressed_video_frames;
                flattened_video_label |= label_height > 0 && label_height * 3 < full_video_label_height;
                captured_ok &= capture(capture_dir, names[scroll_frames++], frame);
            }
            if (pause_run == 1 && pause_fade == PauseFade::Entry && !intermediate && ++entry_frames == 4) {
                for (int y = heading_top; y < heading_bottom; ++y)
                    for (int x = 0; x < frame.width; ++x)
                        mid_fade_heading.push_back(frame.pixels[y * frame.pitch + x] & 0x7fffu);
            }
            pause_frozen &= gGameFrameCounter == pause_game_frame;
            const bool same_size = pause_background.size() == static_cast<std::size_t>(frame.width * height);
            captured_ok &= same_size;
            const auto heading_size = static_cast<std::size_t>((heading_bottom - heading_top) * frame.width);
            if (same_size) {
                bool dim = true, original = true, black = true;
                for (int y = height - 12; y < height; ++y)
                    for (int x = 0; x < frame.width; ++x) {
                        const auto pixel = frame.pixels[y * frame.pitch + x] & 0x7fffu;
                        const auto source = pause_background[y * frame.width + x];
                        dim &= pixel == ((source & 0x7bdeu) >> 1);
                        original &= pixel == source;
                        black &= pixel == 0;
                    }
                if (pause_fade == PauseFade::None)
                    captured_ok &= dim;
                if (pause_run == 1 && pause_step <= 1 && !heading_wobbled && dim &&
                    settled_heading.size() == heading_size) {
                    for (int y = heading_top; y < heading_bottom; ++y)
                        for (int x = 0; x < frame.width; ++x)
                            heading_wobbled |= (frame.pixels[y * frame.pitch + x] & 0x7fffu) !=
                                               settled_heading[(y - heading_top) * frame.width + x];
                }
                if (black)
                    for (int y = 0; y < height - 12 && black; ++y)
                        for (int x = 0; x < frame.width; ++x)
                            black &= (frame.pixels[y * frame.pitch + x] & 0x7fffu) == 0;
                bool clear = dim;
                if (clear)
                    for (int y = 0; y < height - 12 && clear; ++y)
                        for (int x = 0; x < frame.width; ++x)
                            clear &= (frame.pixels[y * frame.pitch + x] & 0x7fffu) ==
                                     ((pause_background[y * frame.width + x] & 0x7bdeu) >> 1);
                fade_black |= black;
                fade_clear |= clear;
                fade_all_dim &= dim;
                fade_intermediate |= !black && !dim && !original;
                fade_last_dim = dim;
                fade_last_original = original;
                fade_last_black = black;
            }
            if (pause_snapshot) {
                if (std::strcmp(pause_snapshot, "video-before-scroll.ppm") == 0)
                    full_video_label_height = top_video_label_height(frame);
                if (same_size && std::strcmp(pause_snapshot, "pause.ppm") == 0) {
                    int heading_pixels = 0;
                    const bool same_heading_size = mid_fade_heading.size() == heading_size;
                    captured_ok &= same_heading_size;
                    for (int y = heading_top; y < heading_bottom; ++y)
                        for (int x = 0; x < frame.width; ++x) {
                            const auto menu = frame.pixels[y * frame.pitch + x] & 0x7fffu;
                            const auto gameplay = pause_background[y * frame.width + x];
                            heading_pixels += menu != ((gameplay & 0x7bdeu) >> 1);
                            settled_heading.push_back(menu);
                            if (same_heading_size) {
                                // The animated heading moves between captures, but its outlines must still blend.
                                const auto midpoint = mid_fade_heading[(y - heading_top) * frame.width + x];
                                for (unsigned shift : {0u, 5u, 10u})
                                    captured_ok &= ((midpoint >> shift) & 31u) >= (((gameplay >> shift) & 31u) / 2);
                            }
                        }
                    captured_ok &= heading_pixels > 100;
                }
                captured_ok &= capture(capture_dir, pause_snapshot, frame);
                pause_snapshot = nullptr;
            }
        } else if (exercise_pause && pause_run == 2 && gCurrentLevelIndex == title_level && gBlockAnims) {
            ++returned_title_frames;
        }
        if (gCurrentLevelIndex == hub_level && gPlayerObject) {
            ++hub_frames;
            if (pause_run == 1 && !gex_pause_menu_active())
                ++resume_frames;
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
        return exercise_pause ? frames < 3000 : frames < frame_limit && hub_frames < hub_frame_limit;
    }
    void *native_handle() const override {
        return handle;
    }

    gex::InputFrame read_actions(bool sample_primary) override {
        gex::InputFrame frame{};
        if (exercise_title_exit) {
            if (sample_primary && gCurrentLevelIndex == title_level && title_frames >= 100 &&
                title_exit_step < std::size(title_exit_steps) && frames >= next_input) {
                frame.character = title_exit_steps[title_exit_step++].key;
                if (frame.character == up) {
                    frame.primary = gex::action(gex::Action::Up);
                    frame.direction = gex::MenuDirection::Up;
                }
                next_input = frames + 48;
            }
            return frame;
        }
        if (exercise_pause && gex_pause_menu_active()) {
            ++pause_tick;
            if (pause_tick + 15 >= next_pause_input) {
                keyboard().key(jump, false);
                keyboard().key(lash, false);
            }
            frame = keyboard().read_actions(sample_primary);
            const auto feed = [&](const auto &steps) {
                if (pause_step < sizeof(steps) / sizeof(*steps) && pause_tick >= next_pause_input) {
                    if (steps[pause_step].snapshot && !pause_snapshot && !snapshot_requested) {
                        pause_snapshot = steps[pause_step].snapshot;
                        snapshot_requested = true;
                        return;
                    }
                    snapshot_requested = false;
                    const auto &step = steps[pause_step++];
                    expect_pause_fade(step.fade);
                    frame.character = step.key;
                    if (frame.character == cancel) {
                        keyboard().key(cancel, true);
                        keyboard().key(cancel, false);
                        frame = keyboard().read_actions(sample_primary);
                    } else if (frame.character == jump || frame.character == lash) {
                        keyboard().key(frame.character, true);
                        keyboard().character(frame.character);
                        frame = keyboard().read_actions(sample_primary);
                    }
                    next_pause_input = pause_tick + 30;
                }
            };
            if (pause_run == 1)
                feed(pause_steps);
            else if (pause_run == 2)
                feed(title_steps);
            else
                feed(quit_steps);
            if (pause_run == 1 && !pause_step) {
                keyboard().character(cancel); // A held Escape must not close the menu by repeating.
                const auto repeat = keyboard().read_actions(sample_primary);
                captured_ok &= !repeat.character;
                if (pause_snapshot)
                    keyboard().key(cancel, false);
            }
            return frame;
        }
        if (exercise_pause && gCurrentLevelIndex == hub_level &&
            ((!pause_run && hub_frames >= 16) || (pause_run == 1 && resume_frames >= 8) ||
             (pause_run == 2 && returned_title_frames >= 50 && hub_frames >= first_hub_end + 16 &&
              gPaletteFadeInitialGreen >= 0x80))) {
            if (!pause_run) {
                keyboard().key(cancel, true);
                frame = keyboard().read_actions(sample_primary);
            } else {
                gex::apply_pause_input(frame);
            }
            if (gGraphicsRedrawRequested) {
                expect_pause_fade(PauseFade::Entry);
                ++pause_run;
                pause_step = 0;
                next_pause_input = pause_tick + 12;
                pause_game_frame = gGameFrameCounter;
                if (pause_run == 2)
                    first_hub_end = hub_frames;
            }
            return frame;
        }
        if (menu_seen && gCurrentLevelIndex == title_level) {
            if (step < sizeof(menu_steps) / sizeof(*menu_steps) && frames >= next_input) {
                frame.character = menu_steps[step++].key;
                if (frame.character == 'X')
                    frame.secondary = gex::action(gex::Action::Jump);
                next_input = frames + 6;
            }
            return frame;
        }
        if (sample_primary && gCurrentLevelIndex == title_level && title_frames >= 50 && frames % 4 < 2 &&
            (!exercise_pause || !pause_run || returned_title_frames >= 50))
            frame.primary = gex::action(gex::Action::Jump);
        return frame;
    }

    unsigned frames = 0;
    unsigned title_frames = 0;
    unsigned hub_frames = 0;
    int last_width = 0;
    bool painted_hub = false;
    bool worker_started = false, voice_seen = false, music_seen = false;
    unsigned pause_run = 0, pause_step = 0, returned_title_frames = 0;
    unsigned title_exit_step = 0;
    bool title_exit_ok() const {
        return title_exit_step == std::size(title_exit_steps) && captured_ok && hub_frames == 0 && frames < frame_limit;
    }

    bool pause_ok() const {
        const bool cadence_ok = !gex_settings_framerate_60() ||
                                (pause_root_interpolated && pause_options_interpolated && pause_confirm_interpolated);
        const bool scroll_ok =
            flattened_video_label && compressed_video_frames >= (gex_settings_framerate_60() ? 2 : 1);
        return pause_run == 3 && pause_step == sizeof(quit_steps) / sizeof(*quit_steps) &&
               returned_title_frames >= 50 && pause_frozen && captured_ok && heading_wobbled && cadence_ok &&
               scroll_ok && pause_fade_ok() && !gex_pause_menu_active() && gex_settings_reload() == 1 &&
               !gex_settings_get()->pause_on_controller_disconnect;
    }

    bool pause_fade_ok() const {
        switch (pause_fade) {
        case PauseFade::None:
            return true;
        case PauseFade::Entry:
            return fade_intermediate && !fade_black && fade_last_dim;
        case PauseFade::Menu:
            return fade_clear && fade_all_dim && !fade_black && fade_last_dim;
        case PauseFade::Resume:
            return fade_intermediate && !fade_black && fade_last_original;
        case PauseFade::Leave:
            return fade_intermediate && fade_black && fade_last_black;
        }
        return false;
    }

    void expect_pause_fade(PauseFade fade) {
        if (!pause_fade_ok()) {
            std::fprintf(stderr, "Missing pause fade: session %u, step %u, fade %d\n", pause_run, pause_step,
                         static_cast<int>(pause_fade));
            captured_ok = false;
        }
        pause_fade = fade;
        fade_intermediate = fade_black = fade_clear = false;
        fade_all_dim = true;
    }

    PauseFade pause_fade = PauseFade::None;
    bool fade_intermediate{}, fade_black{}, fade_clear{}, fade_all_dim{true}, fade_last_dim{}, fade_last_original{},
        fade_last_black{};
    unsigned entry_frames = 0;
    unsigned scroll_frames = 0;
    int full_video_label_height = 0, compressed_video_frames = 0;
    bool flattened_video_label = false;
    std::vector<std::uint16_t> mid_fade_heading, settled_heading;
    bool heading_wobbled = false;
    unsigned pause_tick = 0, last_presented_pause_tick = 0, next_pause_input = 0;
    bool pause_root_interpolated = false, pause_options_interpolated = false, pause_confirm_interpolated = false;

    static int top_video_label_height(gex::FrameView frame) {
        // Isolate the first line of the Output label from the dim gameplay and the line below.
        const int offset = (frame.width - width) / 2;
        int rows = 0;
        for (int y = 24; y < 49; ++y) {
            int bright = 0;
            for (int x = 8; x < 62; ++x) {
                const auto pixel = frame.pixels[y * frame.pitch + x + offset];
                const int red = (pixel >> 10) & 31, green = (pixel >> 5) & 31, blue = pixel & 31;
                bright += green >= 16 && green >= red + 6 && green >= blue + 5;
            }
            if (bright >= 3)
                ++rows;
            else if (rows || y == 39)
                break;
        }
        return rows;
    }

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
    bool exercise_pause;
    bool exercise_title_exit;
    bool pause_frozen = true, snapshot_requested = false;
    unsigned first_hub_end = 0;
    unsigned resume_frames = 0;
    int pause_game_frame = 0;
    const char *pause_snapshot = nullptr;
    std::vector<std::uint16_t> pause_background;
    const char *capture_dir;
    unsigned next_input = 0;
    unsigned last_static = 0;
    bool sampled_static = false;
    bool captured_ok = true;
};
} // namespace

int main(int argc, char **argv) {
    const char *record_demo = std::getenv("GEX_BOOT_RECORD_DEMO");
    const bool demos = argc == 3 && std::strcmp(argv[2], "--demos") == 0;
    const bool save_menu = argc == 3 && std::strcmp(argv[2], "--save-menu") == 0;
    const bool pause_menu = argc == 3 && std::strcmp(argv[2], "--pause-menu") == 0;
    const bool title_exit = argc == 3 && std::strcmp(argv[2], "--title-exit") == 0;
    const bool exe_mode = argc == 2 || save_menu || pause_menu || title_exit || demos ||
                          (argc == 3 && std::strcmp(argv[2], "--silent") == 0);
    if (!exe_mode) {
        std::fputs("usage: gex_boot_test GEX.exe [--silent|--save-menu|--pause-menu|--title-exit|--demos]\n", stderr);
        return 2;
    }
    const char *silent_env = std::getenv("GEX_BOOT_SILENT");
    const bool silent = argc == 3 || (silent_env && std::strcmp(silent_env, "1") == 0);
    if (record_demo && !gex::demo::start_recording(record_demo, true))
        return 1;
    struct DemoCleanup {
        ~DemoCleanup() {
            gex::demo::finish();
        }
    } demo_cleanup;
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
    if (demos) {
        DemoWindow window;
        gex::bind_video_window(&window);
        gex::set_sound_worker_enabled(false);
        const int result = GameMain(1);
        gex::bind_video_window(nullptr);
        SND_Destroy();
        return result == 0 && window.passed() && !nFileHandles && !gAudioDevice ? 0 : 1;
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
    if (record_demo && !gex::demo::set_recording_width(configured_width))
        return 1;
    BootWindow window(handle, save_menu, pause_menu, title_exit);
    gex::bind_video_window(&window);
    gex::set_sound_worker_enabled(!silent);
    const int result = GameMain(1);
    gex::bind_video_window(nullptr);
    SND_Destroy();
    if (title_exit && !window.title_exit_ok()) {
        std::fprintf(stderr, "Title Exit: step %u, frames %u, title frames %u\n", window.title_exit_step, window.frames,
                     window.title_frames);
        return 1;
    }
    if (pause_menu && !window.pause_ok()) {
        std::fprintf(stderr, "Pause menu: session %u, step %u, returned title frames %u, frames %u, hub frames %u\n",
                     window.pause_run, window.pause_step, window.returned_title_frames, window.frames,
                     window.hub_frames);
        return 1;
    }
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
    if (result != 0 || (!title_exit && (window.hub_frames < BootWindow::hub_frame_limit || !window.painted_hub)) ||
        !wide_ok || nFileHandles != 0 || window.worker_started == silent ||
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
    return gex::demo::finish() ? 0 : 1;
}
