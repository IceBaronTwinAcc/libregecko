#include <cstdint>
#include "gex/platform/input.h"
#include "gex/platform/video.h"

// --- video_get_frame_timing_value ---
extern "C" {
extern "C" {
extern int gVideoAviPlaybackState;
}
extern "C" int video_get_frame_timing_value() {
    return gVideoAviPlaybackState;
}
}

// --- video_post_avi_open_request ---
extern "C" bool video_post_avi_open_request(const char *path, volatile int32_t *completion) {
    return gex_queue_intro_video(path, completion);
}
