#pragma once

#include "gex/platform/input.h"

namespace gex::android {

void init_input();
void notify_physical_controller_connected(bool connected);
void merge_input(bool sample_primary, InputFrame &frame);
bool is_skip_pressed();

} // namespace gex::android
