#include "gex/engine/render_api.h"
#include "gex/game/globals.h"
#include "gex/game/ui_api.h"
#include "gex/engine/script_api.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/types.h"
#include <cstddef>
#include "gex/game/object.h"
extern "C" void *memset(void *, int, size_t);
extern "C" int video_get_frame_timing_value(void);
extern "C" void GXINP_ReadPads(void);
extern "C" void graphics_generate_tv_static(void);
extern "C" void graphics_prepare_background_packets(unsigned int);
extern "C" void graphics_request_redraw(int);
extern "C" void CEL_DrawCels(int);
extern "C" int UpdateTimer(void);

extern "C" {
extern int gGraphicsGameOverStaticHorizontalScale, gGraphicsGameOverHorizontalCloseRate,
    gGraphicsGameOverSpriteRotationStep, gGraphicsGameOverTransitionMode, gGraphicsGameOverTransitionCountdown,
    gGraphicsGameOverTransitionFlags, gGraphicsGameOverTransitionStep;
}
extern "C" void main_loop_input_dispatch(void) {
    struct {
        int countdown, shrinking;
        GXObject object;
        int one;
    } state;
    GXObject *object = &state.object;
    int width;
    int frame;
    int done;
    int scaleMask = 0xff0000;
    state.countdown = gGraphicsGameOverTransitionCountdown;
    width = 0x10000;
    frame = 0;
    state.shrinking = 0;
    memset(&state.object, 0, sizeof(state.object));
    state.one = 1;
    (volatile int &)object->gob_xScale = state.one;
    (volatile int &)object->gob_yScale = state.one;
    (volatile int &)object->gob_xpos = 0xa00000;
    object->set_load_data(gScriptCurrentGlob);
    gCameraXPosition = 0;
    gCameraYPosition = 0;
    gLevelM1PlayLevelStateFlag = 0;
    gCameraPreviousFrameXPosition = 0;
    gLevelM1PlayLevelStateFlagSlot3 = 0;
    gGraphicsTilesStateFlagSlot3 = 0;
    done = 0;
    (volatile int &)object->gob_ypos = 0x780000;
    (volatile int &)object->gob_angle = 0xe00000;
    (volatile int &)object->gob_currentFrameGroup = 0x17;
    do {
        ++frame;
        video_get_frame_timing_value();
        GXINP_ReadPads();
        if (!state.shrinking)
            graphics_generate_tv_static();
        graphics_prepare_background_packets(0);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[0], 0, 0, 0xa00000, 0x770000,
                                         gGraphicsGameOverStaticHorizontalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[1], 0xa00000, 0, 0xa00000, 0x770000,
                                         gGraphicsGameOverStaticHorizontalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[2], 0, 0x780000, 0xa00000, 0x780000,
                                         gGraphicsGameOverStaticHorizontalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[3], 0xa00000, 0x780000, 0xa00000, 0x780000,
                                         gGraphicsGameOverStaticHorizontalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[4], 0, 0x770000, width, 0x10000,
                                         gGraphicsGameOverStaticHorizontalScale, 0x1f001f00);
        tiles_queue_draw_mode_and_sprite(&gGameOverTvStaticDrawTiles[5], 0x1410000 - width, 0x770000, width, 0x10000,
                                         gGraphicsGameOverStaticHorizontalScale, 0x1f001f00);
        if (!state.shrinking) {
            width += (0xa00000 - width) / gGraphicsGameOverHorizontalCloseRate;
            if (width >= 0x9f0000 || frame > 0x46) {
                state.shrinking = 1;
                frame = 0;
            }
        } else {
            GOB_DisplayObjectScaleAndRotate(&state.object);
            object->gob_angle += gGraphicsGameOverSpriteRotationStep;
            object->gob_xScale = gGraphicsGameOverTransitionFlags / state.countdown;
            object->gob_angle &= scaleMask;
            object->gob_yScale = object->gob_xScale;
            if (state.countdown <= gGraphicsGameOverTransitionMode || (short)frame > 0x48) {
                frame = 0;
                done = 1;
            }
            state.countdown -= (u32)gGraphicsGameOverTransitionStep;
        }
        UpdateTimer();
        graphics_request_redraw(1);
        CEL_DrawCels(1);
        if (!done)
            done = reinterpret_cast<unsigned char *>(&gInputControllers)[0x05];
    } while (!done);
}
#include "gex/types.h"
#include "gex/engine/script_api.h"
#include "gex/game/ui_api.h"
