#pragma once

#include "../gamepad.h"

#include "gex/platform/input.h"
#include "gex/platform/renderer.h"
#include "gex/platform/video.h"

#include <cstdint>
#include <memory>

namespace gex::dc {

void init_vblank(bool pal);
void shutdown_vblank();
void wait_vblank();
std::uint32_t vblank_count();
void update_vmu_lcd();
bool has_loaded_vmu_save();
unsigned poll_keyboard_movie_keys();
unsigned startup_controller_buttons();

class DreamcastInputBackend final : public InputBackend {
  public:
    InputFrame poll(bool sample_primary) override;
    bool read_joystick(unsigned id, GexJoystickState *state) override;
    void set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) override;

  private:
    Keyboard keyboard_;
    GamepadActions gamepad_;
    unsigned controller_address_{};
};

std::unique_ptr<RendererBackend> create_pvr_renderer();
std::unique_ptr<VideoPlayerBackend> create_video_player();

} // namespace gex::dc
