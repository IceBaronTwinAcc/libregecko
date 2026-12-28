#include "gex/platform/input_demo.h"
#include "gex/game/save.h"
#include "gex/game/settings.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"
#include "gex/engine/render_api.h"
#include "gex/engine/audio_api.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <vector>

extern "C" {
extern unsigned int gRandomStatePrimary, gRandomStateSecondary, gGameRandomGeneratorSeed;
}

namespace gex::demo {
namespace {
constexpr std::size_t snapshot_limit = 65536;
constexpr std::uint32_t end_tag = 0xffffffffu;
using Record = std::array<std::uint32_t, 23>;
using Clock = std::chrono::steady_clock;
std::FILE *file;
bool playback, healthy, ended, omit_intro;
int viewport_width;
std::uint64_t samples;
std::uint32_t checksum;
Clock::time_point started;
Record before;
std::array<std::vector<unsigned char>, 2> storage;
std::vector<char> file_buffer;

template <std::size_t N> std::array<unsigned char, N * 4> encode(const std::array<std::uint32_t, N> &words) {
    std::array<unsigned char, N * 4> bytes{};
    for (std::size_t i = 0; i < N; ++i)
        for (unsigned j = 0; j < 4; ++j)
            bytes[i * 4 + j] = static_cast<unsigned char>(words[i] >> (j * 8));
    return bytes;
}

template <std::size_t N> bool read_words(std::array<std::uint32_t, N> &words) {
    std::array<unsigned char, N * 4> bytes{};
    if (std::fread(bytes.data(), 1, bytes.size(), file) != bytes.size())
        return false;
    for (std::size_t i = 0; i < N; ++i) {
        words[i] = 0;
        for (unsigned j = 0; j < 4; ++j)
            words[i] |= std::uint32_t(bytes[i * 4 + j]) << (j * 8);
    }
    return true;
}

template <std::size_t N> bool write_words(const std::array<std::uint32_t, N> &words) {
    const auto bytes = encode(words);
    return std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
}

void accumulate(const Record &record) {
    for (const auto byte : encode(record))
        checksum = (checksum ^ byte) * 16777619u;
    ++samples;
}

Record context() {
    return {0,
            static_cast<std::uint32_t>(gCurrentLevelIndex),
            static_cast<std::uint32_t>(gGameFrameCounter),
            gPlayerObject ? 1u : 0u,
            gPlayerObject ? static_cast<std::uint32_t>(gPlayerObject->gob_xpos) : 0u,
            gPlayerObject ? static_cast<std::uint32_t>(gPlayerObject->gob_ypos) : 0u,
            static_cast<std::uint32_t>(gCameraXPosition),
            static_cast<std::uint32_t>(gCameraYPosition),
            static_cast<std::uint32_t>(gGameLevelFlowState),
            static_cast<std::uint32_t>(gGameWorldFreezeCount)};
}

bool fail(const char *reason) {
    std::fprintf(stderr, "Input demo: %s at sample %llu\n", reason, static_cast<unsigned long long>(samples));
    healthy = false;
    return false;
}

bool read_record(Record &record) {
    if (!read_words(record))
        return fail("truncated recording");
    if (record[0] != end_tag)
        return true;
    ended = true;
    if (record[1] != static_cast<std::uint32_t>(samples) || record[2] != samples >> 32 || record[3] != checksum ||
        std::any_of(record.begin() + 4, record.end(), [](auto word) { return word != 0; }) || std::fgetc(file) != EOF ||
        std::ferror(file))
        return fail("invalid recording footer");
    return false;
}

bool initialize(const char *path, bool reading) {
    if (file || !path || !*path)
        return false;
    file = std::fopen(path, reading ? "rb" : "wbx");
    if (!file)
        return false;
    file_buffer.resize(65536);
    std::setvbuf(file, file_buffer.data(), _IOFBF, file_buffer.size());
    playback = reading;
    healthy = true;
    ended = false;
    samples = 0;
    checksum = 2166136261u;
    started = Clock::now();
    return true;
}

void close_file() {
    if (std::fclose(file) != 0)
        healthy = false;
    file = nullptr;
    for (auto &bytes : storage)
        bytes.clear();
}
} // namespace

bool start_recording(const char *path, bool skip) {
    if (!initialize(path, false))
        return false;
    omit_intro = skip;
    viewport_width = 320;
    for (unsigned i = 0; i < storage.size(); ++i) {
        auto &bytes = storage[i];
        bytes.resize(snapshot_limit);
        std::size_t size{};
        const auto read = i ? gex_platform_settings_read : gex_platform_save_read;
        const bool present = read(bytes.data(), bytes.size(), &size) != 0;
        if (size >= snapshot_limit) {
            fail("initial storage exceeds snapshot limit");
            close_file();
            return false;
        }
        bytes.resize(present ? size : 0);
    }
    const std::array<std::uint32_t, 6> header{1,
                                              320,
                                              skip ? 1u : 0u,
                                              static_cast<std::uint32_t>(storage[0].size()),
                                              static_cast<std::uint32_t>(storage[1].size()),
                                              0};
    healthy = std::fwrite("GEXDEMO1", 1, 8, file) == 8 && write_words(header);
    for (const auto &bytes : storage)
        healthy = healthy && std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
    if (!healthy)
        close_file();
    return file != nullptr;
}

bool start_playback(const char *path) {
    if (!initialize(path, true))
        return false;
    char magic[8]{};
    std::array<std::uint32_t, 6> header{};
    healthy = std::fread(magic, 1, sizeof(magic), file) == sizeof(magic) && std::memcmp(magic, "GEXDEMO1", 8) == 0 &&
              read_words(header) && header[0] == 1 && header[1] >= 320 && header[1] <= 1024 && !(header[1] & 1) &&
              header[2] <= 1 && header[3] < snapshot_limit && header[4] < snapshot_limit && header[5] == 0;
    if (healthy) {
        viewport_width = static_cast<int>(header[1]);
        omit_intro = header[2] != 0;
        for (unsigned i = 0; i < storage.size(); ++i) {
            storage[i].resize(header[3 + i]);
            healthy = healthy && std::fread(storage[i].data(), 1, storage[i].size(), file) == storage[i].size();
        }
    }
    if (!healthy)
        close_file();
    return file != nullptr;
}

bool active() {
    return file != nullptr;
}

bool replaying() {
    return file && playback;
}

bool skip_intro() {
    return omit_intro;
}

int width() {
    return viewport_width;
}

bool set_recording_width(int width) {
    if (!file || playback || width < 320 || width > 1024 || (width & 1) || samples)
        return false;
    const auto position = std::ftell(file);
    const std::array<std::uint32_t, 1> word{static_cast<std::uint32_t>(width)};
    healthy = healthy && position >= 0 && std::fseek(file, 12, SEEK_SET) == 0 && write_words(word) &&
              std::fseek(file, position, SEEK_SET) == 0;
    viewport_width = width;
    return healthy;
}

void begin_poll() {
    if (file && !playback)
        before = context();
}

void record_poll(const InputFrame &frame, bool sample_primary) {
    if (!file || playback || !healthy)
        return;
    auto record = before;
    record[0] = sample_primary;
    record[10] = frame.primary;
    record[11] = frame.secondary;
    record[12] = frame.character;
    record[13] = static_cast<unsigned>(frame.direction);
    record[14] = frame.focused;
    record[15] = static_cast<std::uint32_t>(gGraphicsRedrawRequested);
    record[16] = static_cast<std::uint32_t>(gMusicPlaybackPaused);
    record[17] = static_cast<std::uint32_t>(gGameMainLoopState);
    record[18] = gRandomStatePrimary;
    record[19] = gRandomStateSecondary;
    record[20] = gGameRandomGeneratorSeed;
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - started).count();
    record[21] = static_cast<std::uint32_t>(elapsed);
    record[22] = static_cast<std::uint32_t>(static_cast<std::uint64_t>(elapsed) >> 32);
    if (!write_words(record))
        fail("recording write failed");
    else
        accumulate(record);
}

bool replay_poll(InputFrame &frame, bool sample_primary) {
    frame = {};
    frame.focused = false;
    if (!replaying() || !healthy || ended)
        return false;
    Record record{};
    if (!read_record(record))
        return false;
    if (record[0] != static_cast<unsigned>(sample_primary) || record[10] >= (1u << 10) || record[11] >= (1u << 10) ||
        record[12] > 255 || record[13] > static_cast<unsigned>(MenuDirection::Down) || record[14] > 1 ||
        record[15] > 2 || record[16] > 1 || record[17] > 2)
        return fail("invalid input or sampling phase");
    const auto current = context();
    for (unsigned i = 1; i < 10; ++i) {
        if (record[i] != current[i]) {
            std::fprintf(stderr, "Input demo: state field %u: actual %08x, expected %08x\n", i, current[i], record[i]);
            return fail("gameplay diverged");
        }
    }
    frame = {record[10], record[11], static_cast<unsigned char>(record[12]), static_cast<MenuDirection>(record[13]),
             record[14] != 0};
    gGraphicsRedrawRequested = static_cast<int>(record[15]);
    if (gMusicPlaybackPaused != static_cast<int>(record[16]))
        gex_music_set_pause_fade(256, record[16] != 0);
    gMusicPlaybackPaused = static_cast<int>(record[16]);
    gGameMainLoopState = static_cast<int>(record[17]);
    accumulate(record);
    return true;
}

int storage_read(bool settings, void *buffer, std::size_t capacity, std::size_t *bytes) {
    if (!replaying())
        return -1;
    if (bytes)
        *bytes = 0;
    const auto &snapshot = storage[settings ? 1 : 0];
    if (!buffer || !capacity || snapshot.empty())
        return 0;
    const auto count = std::min(capacity, snapshot.size());
    std::memcpy(buffer, snapshot.data(), count);
    if (bytes)
        *bytes = count;
    return 1;
}

int storage_write(bool settings, const void *buffer, std::size_t bytes) {
    if (!replaying())
        return -1;
    if (!buffer || !bytes || bytes >= snapshot_limit)
        return 0;
    const auto *begin = static_cast<const unsigned char *>(buffer);
    storage[settings ? 1 : 0].assign(begin, begin + bytes);
    return 1;
}

bool finish() {
    if (!file)
        return true;
    if (!playback) {
        Record footer{end_tag, static_cast<std::uint32_t>(samples), static_cast<std::uint32_t>(samples >> 32),
                      checksum};
        healthy = healthy && write_words(footer);
    } else if (healthy && !ended) {
        Record record{};
        if (read_record(record))
            fail("unconsumed input at shutdown");
    }
    close_file();
    std::fprintf(stderr, "Input demo: %s, %llu samples\n", healthy ? "PASS" : "FAIL",
                 static_cast<unsigned long long>(samples));
    return healthy;
}
} // namespace gex::demo
