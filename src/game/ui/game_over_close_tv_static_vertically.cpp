#include "gex/engine/render_api.h"
#include "gex/game/input_api.h"
#include "gex/game/input_record.h"
#include "gex/game/ui_api.h"
extern "C" {

extern int gGraphicsGameOverStaticVerticalScale;
extern int gGraphicsGameOverVerticalCloseRate;
int video_get_frame_timing_value(void);
void graphics_generate_tv_static(void);
void graphics_prepare_background_packets(int all);
void GXINP_ReadPads(void);
void graphics_request_redraw(int flag);
void CEL_DrawCels(int flag);
int UpdateTimer(void);
void game_over_close_tv_static_vertically(void) {
    int height;
    int bottom;
    int lower;
    height = 0x10000;
    do {
        const int nextHeight = height + (0x780000 - height) / gGraphicsGameOverVerticalCloseRate;
        if (nextHeight >= 0x770000)
            break;
        lower = height + 0x10000;
        video_get_frame_timing_value();
        graphics_generate_tv_static();
        graphics_prepare_background_packets(0);
        GXINP_ReadPads();
        bottom = 0xf00000 - height;
        const int halfWidthFixed =
            ((gGraphicsFramebufferWidth > 320 ? gGraphicsFramebufferWidth : 320) / 2) << 16;
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[6], 0, 0, halfWidthFixed, height,
                                         gGraphicsGameOverStaticVerticalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[7], halfWidthFixed, 0, halfWidthFixed, height,
                                         gGraphicsGameOverStaticVerticalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[8], 0, bottom, halfWidthFixed, lower,
                                         gGraphicsGameOverStaticVerticalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[9], halfWidthFixed, bottom, halfWidthFixed, lower,
                                         gGraphicsGameOverStaticVerticalScale, 0x1f001f00);
        height = nextHeight;
        UpdateTimer();
        graphics_request_redraw(1);
        CEL_DrawCels(1);
    } while (!reinterpret_cast<GXInputRecord *>(&gInputControllers)[0].gxir_padButtons.buttonA);
}
}