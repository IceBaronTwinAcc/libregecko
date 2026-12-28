#pragma once

#include "gex/platform/input.h"

#include <cstddef>

namespace gex::demo {

bool start_recording(const char *path, bool skip_intro);
bool start_playback(const char *path);
bool finish();
bool active();
bool replaying();
bool skip_intro();
int width();
bool set_recording_width(int width);
void begin_poll();
void record_poll(const InputFrame &frame, bool sample_primary);
bool replay_poll(InputFrame &frame, bool sample_primary);

// -1 leaves normal storage in control; playback reads/writes only its private snapshot.
int storage_read(bool settings, void *buffer, std::size_t capacity, std::size_t *bytes);
int storage_write(bool settings, const void *buffer, std::size_t bytes);

} // namespace gex::demo
