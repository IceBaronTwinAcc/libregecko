#pragma once

#include "gex/platform/input.h"
#include "gex/platform/renderer.h"
#include "gex/platform/video.h"

#include <cstdint>
#include <memory>

namespace gex::dc {

void init_vblank();
void shutdown_vblank();
void wait_vblank();
std::uint32_t vblank_count();
void update_vmu_lcd();

class DreamcastInputBackend final : public InputBackend {
  public:
    InputFrame poll(bool sample_primary) override;
    bool read_joystick(unsigned id, GexJoystickState *state) override;
    void set_rumble(unsigned id, float intensity, std::uint32_t duration_ms) override;

  private:
    std::uint32_t prev_buttons_{0};
};

std::unique_ptr<RendererBackend> create_pvr_renderer();
std::unique_ptr<VideoPlayerBackend> create_video_player();

} // namespace gex::dc
