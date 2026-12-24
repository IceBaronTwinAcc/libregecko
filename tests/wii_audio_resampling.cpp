#include "../src/platform/wii/pcm_resampler.h"

#include <array>
#include <cstdio>

namespace {
struct Source {
    unsigned cursor{};

    void operator()(std::int16_t *samples, std::size_t bytes) {
        for (std::size_t i = 0; i < bytes / 4; ++i, ++cursor) {
            const auto value = static_cast<std::int16_t>(static_cast<int>(cursor % 2000) * 32 - 32000);
            *samples++ = value;
            *samples++ = static_cast<std::int16_t>(-value);
        }
    }
};
} // namespace

int main() {
    gex::wii::PcmResampler whole(22050), split(22050);
    Source source_a, source_b;
    std::array<std::int16_t, 48000 * 2> a{}, b{};
    const auto read_a = [&](auto *samples, auto bytes) { source_a(samples, bytes); };
    const auto read_b = [&](auto *samples, auto bytes) { source_b(samples, bytes); };
    whole.render(a.data(), 48000, read_a);
    unsigned cursor = 0;
    for (unsigned size : {1u, 17u, 1024u, 3u, 511u, 46444u}) {
        split.render(b.data() + cursor * 2, size, read_b);
        cursor += size;
    }
    bool ok = a == b;
    for (unsigned i = 0; i < 48000; ++i) {
        const unsigned position = i * 22050u;
        const unsigned index = position / 48000;
        const int phase = position % 48000;
        const int left = static_cast<int>(index % 2000) * 32 - 32000;
        const int right = static_cast<int>((index + 1) % 2000) * 32 - 32000;
        const int expected = (left * (48000 - phase) + right * phase) / 48000;
        ok &= a[i * 2] == expected && a[i * 2 + 1] == -expected;
    }
    gex::wii::PcmResampler extremes(22050);
    extremes.render(a.data(), 48000, [](std::int16_t *samples, std::size_t bytes) {
        for (std::size_t i = 0; i < bytes / 4; ++i) {
            *samples++ = INT16_MIN;
            *samples++ = INT16_MAX;
        }
    });
    for (unsigned i = 0; i < 48000; ++i)
        ok &= a[i * 2] == INT16_MIN && a[i * 2 + 1] == INT16_MAX;
    if (!ok)
        std::fputs("Wii PCM interpolation, pitch or buffer-continuity regression\n", stderr);
    return ok ? 0 : 1;
}
