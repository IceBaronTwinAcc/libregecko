#pragma once

#include <algorithm>
#include <cmath>

namespace gex::dc {

constexpr int music_voice_gain = 65;
constexpr int one_shot_voice_gain = 56;

inline int voice_volume(int base_gain, int master_percent, int level = 0) {
    const int master = std::clamp(master_percent, 0, 100);
    if (!master || level <= -10000)
        return 0;
    return static_cast<int>(std::lround(base_gain * (master / 100.0) * std::pow(10.0, level / 2000.0)));
}

} // namespace gex::dc
