#include "gex/engine/debug.h"
#include "gex/engine/render_api.h"
extern "C" {
struct GraphicsFillRect;
int open_graphics(GraphicsFillRect *, unsigned char, unsigned char, unsigned char);
unsigned int graphics_open_noop_probe();
void GFX_SetGraphicsInited(char);

extern "C" {
extern const char kStrGraphicsRuntimeGFXOpenGraphics[];
}

extern "C" void gfx_open_graphics(int) {
    open_graphics((GraphicsFillRect *)gGraphicsDisplayViewports[0], 0, 0, 0);
    open_graphics((GraphicsFillRect *)gGraphicsDisplayViewports[1], 0, 0, 0);
    graphics_open_noop_probe();
    GFX_SetGraphicsInited(1);
    TracePrintf_Debug(kStrGraphicsRuntimeGFXOpenGraphics);
}
}
