#pragma once

namespace gex {

enum class GraphicsApi : int {
    automatic = -1,
    software = 0,
    opengl = 1,
    opengles = 2,
    webgl2 = 3,
    vulkan = 4,
    metal = 5,
    direct3d11 = 6,
    direct3d12 = 7,
};

int graphics_api_count();
GraphicsApi graphics_api_at(int index);
GraphicsApi active_graphics_api();
const char *graphics_api_name(GraphicsApi api);

} // namespace gex
