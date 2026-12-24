#pragma once

#include <algorithm>

namespace gex::wii {

struct VideoViewport {
    float left{}, top{}, right{1}, bottom{1};
};

inline VideoViewport integer_viewport(int width, int height, int output_width, int output_height, bool wide,
                                      VideoViewport bounds) {
    const float pixel_aspect = wide ? 4.0f / 3.0f : 1.0f;
    const int available_width = static_cast<int>((bounds.right - bounds.left) * output_width * pixel_aspect + 0.5f);
    const int available_height = static_cast<int>((bounds.bottom - bounds.top) * output_height + 0.5f);
    const int scale = std::min(available_width / width, available_height / height);
    if (!scale)
        return bounds;
    const float half_width = width * scale / (2 * output_width * pixel_aspect);
    const float half_height = static_cast<float>(height * scale) / (2 * output_height);
    const float center_x = (bounds.left + bounds.right) * 0.5f;
    const float center_y = (bounds.top + bounds.bottom) * 0.5f;
    return {center_x - half_width, center_y - half_height, center_x + half_width, center_y + half_height};
}

} // namespace gex::wii
