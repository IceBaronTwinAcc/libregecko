#pragma once

namespace gex::android {

void init_input();
bool consume_back_trigger();
void vibrate(bool press);
void set_refresh_rate(int frames_per_second);

} // namespace gex::android
