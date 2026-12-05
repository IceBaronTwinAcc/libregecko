#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/level_state.h"
#include "gex/game/object.h"

#include "gex/engine/globals.h"
#include "gex/engine/level_api.h"
#include "gex/engine/debug.h"
#include "gex/game/gob.h"
#include "gex/game/player_api.h"

// --- camera_apply_scroll_and_clamp ---
extern "C" {

void camera_apply_scroll_and_clamp() {
    int mapExtent;
    gCameraPreviousXPosition = gCameraXPosition;
    gLevelCameraStateValue = gCameraYPosition;
    gCameraXPosition = gCameraXPosition + gCameraScrollDeltaX;
    gCameraYPosition = gCameraYPosition + gLevelCameraStateFlag;
    if (gCameraXPosition < 0)
        gCameraXPosition = 0;
    if (gCameraYPosition < 0)
        gCameraYPosition = 0;
    mapExtent = static_cast<int32_t>(gex::archive_word(gBlockAnims->map + 4));
    if (mapExtent - 0x1400000 <= gCameraXPosition)
        gCameraXPosition = mapExtent - 0x1410000;
    mapExtent = static_cast<int32_t>(gex::archive_word(gBlockAnims->map + 8));
    if (mapExtent - 0xf00000 <= gCameraYPosition)
        gCameraYPosition = mapExtent - 0xf10000;
}
}

// --- camera_center_x_on_ordered_targets ---

extern "C" {
void camera_center_x_on_ordered_targets(int x1, int x2, int x3, unsigned int order) {
    switch (order) {
    case 1:
        gCameraXPosition = x1 - (((x1 - x3) + 0x1400000) >> 1);
        return;
    case 2:
        gCameraXPosition = x1 - (((x1 - x2) + 0x1400000) >> 1);
        return;
    case 3:
        gCameraXPosition = x2 - (((x2 - x3) + 0x1400000) >> 1);
        return;
    case 4:
        gCameraXPosition = x2 - (((x2 - x1) + 0x1400000) >> 1);
        return;
    case 5:
        gCameraXPosition = x3 - (((x3 - x2) + 0x1400000) >> 1);
        return;
    case 6:
        gCameraXPosition = x3 - (((x3 - x1) + 0x1400000) >> 1);
    }
}
}

// --- camera_clid ---
extern "C" {
extern int gLevelCameraPositionAssertionText;

void CameraClid(GXObject *LevelRelated, int *collisionEventState) {
    int CameraID;
    unsigned int flags_shifted;
    unsigned int nd_val;

    if (*collisionEventState == 0)
        return;

    flags_shifted = (LevelRelated->hit_object()->gob_flags & 0xf00) >> 8;
    nd_val = static_cast<unsigned int>(*LevelRelated->hit_other_box()) & 0xffff;

    if (nd_val != 1)
        return;
    if (flags_shifted != 2)
        return;

    CameraID = LevelRelated->gob_work7;
    if (CameraID <= 0) {
        assert_fail((const char *)&gLevelCameraPositionAssertionText, LevelRelated->gob_xpos >> 16,
                    LevelRelated->gob_ypos >> 16);
        return;
    }

    {
        unsigned char *currentDoorIDPtr = (unsigned char *)((char *)&gLevelStartDoorFlags + gTransitionLevelId);
        int currentDoorID = 0;
        currentDoorID = *currentDoorIDPtr;
        if (currentDoorID != CameraID) {
            *currentDoorIDPtr = (unsigned char)CameraID;
            LevelRelated->gob_work1 = 0;
            LevelRelated->gob_work2 = 0;
            LevelRelated->gob_currentFrameIndex = 0;
            LevelRelated->gob_work0 = static_cast<int32_t>(1);
            LevelRelated->gob_currentFrameGroup = 0;
            VFX_Play(0x4a);
        }
    }
}
}

// --- camera_draw ---
extern "C" {
extern "C" void CameraDraw(void *cameraObject) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(cameraObject));
}
}

// --- camera_get_player_facing_index ---
extern "C" {

extern int kPlayerBubbleMotionSteps[4];
int camera_get_player_facing_index(void) {
    int dir = 6;
    if (gPlayerObject) {
        switch (kPlayerMotionStateFlags[gPlayerObject->gob_state] >> 28) {
        case 0:
        case 1:
        case 4:
            return gPlayerObject->gob_flags & 0x80000000u ? 10 : 6;
        case 2:
            return (gPlayerObject->gob_flags & 0x80000000u ? 8 : 0) | (gPlayerObject->gob_angle >> 21);
        case 3:
        case 5:
            dir = *(int *)(reinterpret_cast<char *>(kPlayerBubbleMotionSteps) +
                           ((int)(static_cast<uint32_t>(gPlayerObject->gob_angle) & 0xffcfffffu) >> 20));
            break;
        }
    }
    return dir;
}
}

// --- camera_project_depth_scaled_x ---

extern "C" int camera_project_depth_scaled_x(int coordinate, unsigned int projectionReciprocal) {
    int value = (coordinate - gCameraDepthScaleOriginX) * 16;
    if ((projectionReciprocal & 0xfffffff0U) != 0)
        value /= ((int)projectionReciprocal >> 4);
    return value * 256 + gCameraDepthScaleOriginX;
}

// --- camera_project_depth_scaled_y ---

extern "C" int camera_project_depth_scaled_y(int coordinate, unsigned int projectionReciprocal) {
    int value = (coordinate - gCameraDepthScaleOriginY) * 16;
    if ((projectionReciprocal & 0xfffffff0U) != 0)
        value = value / ((int)projectionReciprocal >> 4);
    return value * 256 + gCameraDepthScaleOriginY;
}
