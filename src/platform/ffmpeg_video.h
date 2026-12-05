#pragma once

#include <cstdint>

namespace gex {

class VideoWindow;

bool ffmpeg_play_video(VideoWindow *window, const char *path, volatile int32_t *completion);
void ffmpeg_cancel_video();

} // namespace gex
