#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"

extern "C" {

extern int gLevelMapPlayerTransitionFrames;

void map_draw_player_transition_sprite(int, int);
int map_resolve_player_tv_destination(GXObject *, int);
GXObject *GOB_FindWithWork0(int type, int work0);
void map_step_turn_animation(GXObject *);
void map_select_walk_animation_for_direction(GXObject *, int, int);
void map_choose_shortest_turn_direction(GXObject *);

void MapPlayerDraw(GXObject *gob) {
    struct {
        int y;
        int xScale;
        int yScale;
        int work9;
    } saved;
    int restore;
    int step;
    int level;
    int index;
    int i;
    GXObject *other;
    int n;

    switch (gLevelTransitionProxyCoordinates[4][0]) {
    case 0:
        restore = 0;
        if (gLevelTransitionProxyCoordinates[5][0] && gob->gob_work3 == -2) {
            gLevelTransitionProxyCoordinates[5][0] = 0;
            gob->gob_work3 = 0;
            gob->gob_xScale = 0x10000;
            gob->gob_yScale = 0x10000;
        }
        if (gob->gob_work3 <= -2) {
            map_step_turn_animation(gob);
            gob->gob_work3++;
            if (gLevelTransitionProxyCoordinates[5][0]) {
                gLevelMapPlayerVerticalPosition += gLevelMapPlayerTransitionStep;
                saved.y = gob->gob_ypos;
                gob->gob_ypos = gLevelMapPlayerVerticalPosition;
            } else {
                gob->gob_ypos += gLevelMapPlayerTransitionStep;
                saved.y = gob->gob_ypos;
            }
            saved.xScale = gob->gob_xScale;
            saved.yScale = gob->gob_yScale;
            saved.work9 = gob->gob_rect;
            restore = 1;
            step = gob->gob_work3 + gLevelTransitionProxyCoordinates[5][1] + 2;
            if (gob->gob_xScale != gob->gob_yScale) {
                if (!gob->gob_xScale)
                    gob->gob_xScale = gob->gob_yScale;
                else if (!gob->gob_yScale)
                    gob->gob_yScale = gob->gob_xScale;
            }
            if (gob->gob_xScale > 0)
                gob->gob_xScale -= step * gLevelTransitionProxyCoordinates[7][1];
            else
                gob->gob_xScale += step * gLevelTransitionProxyCoordinates[7][1];
            if (gob->gob_yScale > 0)
                gob->gob_yScale -= step * gLevelTransitionProxyCoordinates[7][1];
            else
                gob->gob_yScale += step * gLevelTransitionProxyCoordinates[7][1];
            gob->gob_lastDrawFrame = 0;
        } else if (gob->gob_work3 == 1 && gob->gob_work0 > 5) {
            gob->gob_work5 = gob->gob_work6;
            map_select_walk_animation_for_direction(
                gob, gex::level_transition_player_proxy().gob_xpos - gLevelTransitionProxyCoordinates[3][0],
                gex::level_transition_player_proxy().gob_ypos - gLevelTransitionProxyCoordinates[3][1]);
            map_choose_shortest_turn_direction(gob);
            map_step_turn_animation(gob);
            gob->gob_xpos = gLevelTransitionProxyCoordinates[3][0];
            gob->gob_ypos = gLevelTransitionProxyCoordinates[3][1];
            gLevelTransitionProxyCoordinates[3][0] = gLevelTransitionProxyCoordinates[2][0];
            gLevelTransitionProxyCoordinates[3][1] = gLevelTransitionProxyCoordinates[2][1];
            gLevelTransitionProxyCoordinates[2][0] = gLevelTransitionProxyCoordinates[1][0];
            gLevelTransitionProxyCoordinates[2][1] = gLevelTransitionProxyCoordinates[1][1];
            gLevelTransitionProxyCoordinates[1][0] = gLevelTransitionProxyCoordinates[0][0];
            gLevelTransitionProxyCoordinates[1][1] = gLevelTransitionProxyCoordinates[0][1];
            gLevelTransitionProxyCoordinates[0][0] = gex::level_transition_player_proxy().gob_xpos;
            gLevelTransitionProxyCoordinates[0][1] = gex::level_transition_player_proxy().gob_ypos;
        } else if (gob->gob_work3 == -1) {
            n = gLevelMapPlayerRenderFrame;
            if (n < 4)
                n--;
            else
                n = 4;
            if (n - gob->gob_work0 == -2) {
                other = GOB_FindWithWork0(0xdc, gob->gob_work1 & 0xffff);
                level = other->gob_work1;
                if (level < 0)
                    SND_PlaySoundNoPosition(0x9d, 0xff);
                else if (gLevelRemoteCollectionFlags[level] & 2)
                    SND_PlaySoundNoPosition(0x97, 0xff);
                else if (gLevelRemoteCollectionFlags[level] & 1) {
                    index = gLevelEntryMetadataTable[level].info & 0xf;
                    SND_PlaySoundNoPosition(gLevelMapLevelIconFrames[index], 0xff);
                    if (index == 4)
                        VFX_Play(7);
                } else
                    SND_PlaySoundNoPosition(0x9d, 0xff);
                gob->gob_work0 = gLevelMapPlayerRenderFrame - 1;
                gob->gob_work5 = gob->gob_work6;
                if (gob->gob_work5 != 4) {
                    gob->gob_currentFrameGroup = 0x19;
                    gob->gob_work2 = 8;
                }
                gob->gob_work6 = 4;
                gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
                map_choose_shortest_turn_direction(gob);
            }
            map_step_turn_animation(gob);
            i = gob->gob_work0;
            if (gLevelTransitionProxyCoordinates[i][0]) {
                gob->gob_xpos = gLevelTransitionProxyCoordinates[i][0];
                gob->gob_ypos = gLevelTransitionProxyCoordinates[i][1];
            }
            gob->gob_work0 = --i;
            if (i < 0) {
                other = GOB_FindWithWork0(0xdc, gob->gob_work1 & 0xffff);
                level = other->gob_work1;
                if (((unsigned char)gLevelEntryMetadataTable[level].info & 0xf) == 2 &&
                    (gLevelRemoteCollectionFlags[level] & 1))
                    SND_PlaySoundNoPosition(0xa0, 0xff);
                gob->gob_work0 = 0;
                gob->gob_work3 = 0;
                gob->gob_currentFrameGroup = 0x19;
                gob->gob_work2 = 8;
                gob->gob_work6 = 4;
                gob->gob_currentFrameIndex %= 8;
            }
        } else if (gob->gob_work0) {
            if (gob->gob_work0 == 1) {
                gob->gob_work5 = gob->gob_work6;
                map_select_walk_animation_for_direction(
                    gob, gex::level_transition_player_proxy().gob_xpos - gLevelTransitionProxyCoordinates[8][0],
                    gex::level_transition_player_proxy().gob_ypos - gLevelTransitionProxyCoordinates[8][1]);
                map_choose_shortest_turn_direction(gob);
            }
            map_step_turn_animation(gob);
            if (gob->gob_work0 > 3) {
                gLevelTransitionProxyCoordinates[3][0] = gLevelTransitionProxyCoordinates[2][0];
                gLevelTransitionProxyCoordinates[3][1] = gLevelTransitionProxyCoordinates[2][1];
            }
            if (gob->gob_work0 > 2) {
                gLevelTransitionProxyCoordinates[2][0] = gLevelTransitionProxyCoordinates[1][0];
                gLevelTransitionProxyCoordinates[2][1] = gLevelTransitionProxyCoordinates[1][1];
            }
            if (gob->gob_work0 > 1) {
                gLevelTransitionProxyCoordinates[1][0] = gLevelTransitionProxyCoordinates[0][0];
                gLevelTransitionProxyCoordinates[1][1] = gLevelTransitionProxyCoordinates[0][1];
            }
            gLevelTransitionProxyCoordinates[0][0] = gex::level_transition_player_proxy().gob_xpos;
            gLevelTransitionProxyCoordinates[0][1] = gex::level_transition_player_proxy().gob_ypos;
            gob->gob_work0++;
            if (gLevelMapPlayerRenderFrame < 4)
                gLevelMapPlayerRenderFrame++;
        }
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
        gob->gob_currentFrameIndex = gob->gob_work4 >> 16;
        gob->gob_work4 += 0x8000;
        if (gob->gob_currentFrameIndex >= gob->gob_work2) {
            gob->gob_work4 = 0;
            gob->gob_currentFrameIndex = 0;
        }
        if (restore) {
            gob->gob_xScale = saved.xScale;
            gob->gob_yScale = saved.yScale;
            gob->gob_rect = saved.work9;
            gob->gob_ypos = saved.y;
        }
        break;
    case 1:
        if (gLevelMapPlayerTransitionFrames < ++gLevelTransitionProxyCoordinates[6][1]) {
            map_resolve_player_tv_destination(gob, gLevelTransitionProxyCoordinates[4][1]);
            gob->gob_work1 = (gob->gob_work1 & 0xffff0000) | gLevelTransitionProxyCoordinates[4][1];
            GOB_FindWithWork0(0xdc, gLevelTransitionProxyCoordinates[4][1]);
            gLevelTransitionProxyCoordinates[4][0] = 2;
            gLevelTransitionProxyCoordinates[6][1] = 0;
            return;
        }
        map_draw_player_transition_sprite(gob->gob_xpos, gob->gob_ypos);
        break;
    case 2:
        if (gLevelMapPlayerTransitionFrames < ++gLevelTransitionProxyCoordinates[6][1]) {
            gLevelTransitionProxyCoordinates[4][0] = 0;
            return;
        }
        map_draw_player_transition_sprite(gob->gob_xpos, gob->gob_ypos);
        break;
    }
}
}
