#pragma once

#include "gex/platform/input.h"
#include <SDL.h>

namespace gex::android {

void init_input();
void shutdown_input();
void handle_controller_event(const SDL_Event &event);
void merge_input(bool sample_primary, InputFrame &frame);
bool is_skip_pressed();

} // namespace gex::android
