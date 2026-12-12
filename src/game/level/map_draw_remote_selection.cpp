#include "gex/game/offset.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/game/globals.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/save.h"
#include "gex/engine/render_api.h"
#include <cstdio>
extern "C" {
extern int p0;
extern int p1;
extern int p2;
extern int p3;
extern int p4;
extern int p5;
extern int p6;
extern int p7;
extern int p8;
extern int p9;
extern int p10;
extern int p11;
extern int p12;
extern int p13;
extern int p14;
}

extern "C" {
extern int gLevelMapRemoteSelectionColors[];
extern int gLevelMapSelectedRemoteIndex;
extern Offset gLevelMapRemoteSelectionOffsets[];

extern unsigned char gLevelMapDrawRemoteSelectionTableSlot2[];
extern unsigned char gLevelMapRemoteLabelData[];

int map_get_tv_slot_x_position(GXObject *gob, int id);
int math_quantize_direction_between_points(int x0, int y0, int x1, int y1);
void GOB_DisplayCelToQuad(GXObject *gob, int cel, unsigned int x0, unsigned int y0, unsigned int x1, unsigned int y1,
                          unsigned int x2, unsigned int y2, unsigned int x3, unsigned int y3);

int map_advance_to_available_tv(int id, int step);
void password_encode_game_progress(char *buf);
int TXT_PixelLength(char *text);
void TXT_DrawPrintFP(int x, int y, const char *text, ...);
}

extern "C" void map_draw_remote_selection(GXObject *gob) {
    int tx;
    int x;
    int ty;
    int directionIndex;
    int dx;
    int dy;
    int w;
    int n;
    int id;
    int scale;
    int len;
    char buf[32];

    gob->gob_flags2 |= 0x1000000;
    gob->gob_ypos = gob->gob_work0;
    gob->gob_currentFrameGroup = 0x12;
    gob->gob_currentFrameIndex = 0;
    gob->gob_xpos = 0;
    gob->gob_rect = 0x1281;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    gob->gob_rect = 0;
    if (gob->gob_work6) {
        gob->gob_work6--;
        x = map_get_tv_slot_x_position(gob, gob->gob_work4);
        if (x) {
            auto *target = gob->work_ptr_slot<GXObject>(5);
            tx = target->gob_xpos;
            ty = target->gob_ypos;
            directionIndex = math_quantize_direction_between_points(x, 0x360000, tx, ty) >> 21;
            gob->gob_rect = gLevelMapRemoteSelectionColors[gLevelMapSelectedRemoteIndex];
            if (!gLevelMapRemoteSelectionColors[++gLevelMapSelectedRemoteIndex])
                gLevelMapSelectedRemoteIndex = 0;
            gob->gob_currentFrameGroup = 0x1f;
            gob->gob_currentFrameIndex = 0;
            dx = gLevelMapRemoteSelectionOffsets[directionIndex].dx;
            dy = gLevelMapRemoteSelectionOffsets[directionIndex].dy;
            // The quad takes screen coordinates; the remote and spark sprites take world coordinates.
            const int screen_offset_x = gRenderCameraOffsetX * 0x10000 - gLevelM1PlayLevelStateFlag;
            const int screen_offset_y = -gLevelM1PlayLevelStateFlagSlot3;
            const int source_x = x + screen_offset_x;
            const int source_y = 0x360000 + screen_offset_y;
            const int target_x = tx + screen_offset_x;
            const int target_y = ty + screen_offset_y;
            GOB_DisplayCelToQuad(gob, 0, source_x + dx, source_y + dy, source_x - dx, source_y - dy, target_x - dx,
                                 target_y - dy, target_x + dx, target_y + dy);
            gob->gob_xpos = tx;
            gob->gob_currentFrameGroup = 0x1e;
            gob->gob_currentFrameIndex = 0;
            gob->gob_ypos = ty;
            gob->gob_angle = (UTL_ReallyRandom32() & 0xff) << 16;
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
            gob->gob_angle = 0;
            gob->gob_rect = 0;
        }
    }
    w = (4 - gob->gob_work2) * 5 << 19;
    if (gob->gob_work0 > -0x400000) {
        if (w <= 0x280000) {
            gob->gob_currentFrameGroup = (unsigned short)0x15;
            gob->gob_currentFrameIndex = 0;
            gob->gob_xpos = 0x280000;
            gob->gob_ypos = gob->gob_work0 + 0x280000;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        } else {
            gob->gob_currentFrameGroup = 0x14;
            gob->gob_currentFrameIndex = gLevelTransitionProxyCoordinates[7][0];
            gob->gob_ypos = gob->gob_work0 + 0x280000;
            gob->gob_xpos = w;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
            gLevelTransitionProxyCoordinates[7][0] = gob->gob_currentFrameIndex + 1;
        }
    }
    if (gob->gob_work7) {
        id = map_advance_to_available_tv(0, gob->gob_work1 + 1);
        n = 0;
        if (gob->gob_work7 > 0) {
            do {
                w += 0x280000;
                if (gob->gob_flashTime != id) {
                    if (gob->gob_work0 > -0x400000 && w >= 0x1180000) {
                        scale = gob->gob_xScale;
                        gob->gob_ypos = gob->gob_work0 + 0x280000;
                        gob->gob_xScale = -gob->gob_xScale;
                        gob->gob_currentFrameGroup = 0x15;
                        gob->gob_currentFrameIndex = 0;
                        gob->gob_xpos = 0x1180000;
                        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
                        gob->gob_xScale = scale;
                        break;
                    }
                    if (--*(gLevelMapDrawRemoteSelectionTableSlot2 + id) > 0x40) {
                        gLevelMapDrawRemoteSelectionTableSlot2[id] = 2;
                        gLevelMapDrawRemoteSelectionTable[id]++;
                    }
                    gob->gob_currentFrameGroup =
                        gLevelMapRemoteLabelData[(gLevelEntryMetadataTable[id].info & 0xf) * 3 +
                                                 gLevelRemoteDiscoveryFlags[id]];
                    gob->gob_currentFrameIndex = gLevelMapDrawRemoteSelectionTable[id];
                    gob->gob_xpos = w;
                    if (gob->gob_work5 && gob->gob_work4 == id)
                        gob->gob_ypos = 0x360000;
                    else
                        gob->gob_ypos = gob->gob_work0 + 0x1e0000;
                    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
                    gLevelMapDrawRemoteSelectionTable[id] = (unsigned char)gob->gob_currentFrameIndex;
                }
                id = map_advance_to_available_tv(id, 1);
                ++n;
            } while (gob->gob_work7 > n);
        }
        if (gob->gob_flashTime >= 0) {
            gob->gob_currentFrameGroup =
                gLevelMapRemoteLabelData[(gLevelEntryMetadataTable[gob->gob_flashTime].info & 0xf) * 3 +
                                         gLevelRemoteDiscoveryFlags[gob->gob_flashTime]];
            gob->gob_xpos = gob->gob_newState;
            gob->gob_ypos = gob->gob_oldContourDist;
            gob->gob_xScale = gob->gob_extra100[1];
            gob->gob_currentFrameIndex = 0;
            gob->gob_yScale = gob->gob_extra100[1];
            GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
            gob->gob_xScale = 0x10000;
            gob->gob_yScale = 0x10000;
        } else {
            gob->gob_currentFrameGroup = 0x13;
            gob->gob_currentFrameIndex = 0;
            if (gob->gob_work5)
                gob->gob_ypos = 0x400000;
            else
                gob->gob_ypos = gob->gob_work0 + 0x280000;
            gob->gob_xpos = 0xa00000;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        }
    } else if (gob->gob_work0 > -0x400000) {
        gob->gob_currentFrameGroup = 0x13;
        gob->gob_currentFrameIndex = 0;
        gob->gob_ypos = gob->gob_work0 + 0x280000;
        gob->gob_xpos = 0xa00000;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    }
    if (gob->gob_state == 6) {
        gob->gob_xScale = gob->gob_maxyVel;
        gob->gob_yScale = gob->gob_maxyVel;
        gob->gob_xpos = gob->gob_xAccl;
        gob->gob_currentFrameGroup = 0x1d;
        gob->gob_currentFrameIndex = 0;
        gob->gob_ypos = gob->gob_yAccl;
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
        if (gob->gob_maxyVel == 0x10000) {
            if (gex_save_get_active_slot() >= 0 && gex_save_get_last_vhs_result() > 0)
                std::snprintf(buf, sizeof(buf), "SAVED SLOT %d", gex_save_get_active_slot() + 1);
            else
                password_encode_game_progress(buf);
            len = TXT_PixelLength(buf);
            tiles_queue_draw_mode_and_sprite(0, gob->gob_xpos + (-0x80000 - len) / 2 + 0x60000, gob->gob_ypos - 0x90000,
                                             len + 0x80000, 0xd0000, 0, 0x1f81);
            TXT_DrawPrintFP(gob->gob_xpos - len / 2 + 0x60000, gob->gob_ypos - 0x60000, buf);
        }
        gob->gob_xScale = 0x10000;
        gob->gob_yScale = 0x10000;
    }
}
