#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace gex::wii {

class PcmResampler {
  public:
    static constexpr unsigned output_rate = 48000;

    explicit PcmResampler(unsigned input_rate) : input_rate(input_rate) {}

    template <class Read> void render(std::int16_t *output, std::size_t frames, Read read) {
        if (!initialized) {
            current = next(read);
            following = next(read);
            initialized = true;
        }
        for (std::size_t i = 0; i < frames; ++i) {
            for (unsigned channel = 0; channel < 2; ++channel)
                *output++ = static_cast<std::int16_t>((current[channel] * static_cast<int>(output_rate - phase) +
                                                       following[channel] * static_cast<int>(phase)) /
                                                      static_cast<int>(output_rate));
            phase += input_rate;
            while (phase >= output_rate) {
                phase -= output_rate;
                current = following;
                following = next(read);
            }
        }
    }

  private:
    template <class Read> std::array<std::int16_t, 2> next(Read read) {
        if (cursor == source.size()) {
            read(source.data(), sizeof(source));
            cursor = 0;
        }
        const auto left = source[cursor++];
        const auto right = source[cursor++];
        return {left, right};
    }

    std::array<std::int16_t, 1024> source{};
    std::array<std::int16_t, 2> current{}, following{};
    std::size_t cursor{source.size()};
    unsigned input_rate, phase{};
    bool initialized{};
};

} // namespace gex::wii
