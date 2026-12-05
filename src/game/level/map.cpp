#include "gex/game/globals.h"
#include <stdint.h>
#include "gex/game/object.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object_storage.h"
#include <cstring>
#include "gex/game/path_cursor.h"
#include "gex/engine/debug.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"

// --- map_advance_to_available_tv ---
extern "C" {
int map_advance_to_available_tv(int selectedTv, int remainingCount) {
    do {
        selectedTv = selectedTv + 1;
        if (selectedTv >= 0x90) {
            selectedTv = 0;
        }
        if (((unsigned char *)((char *)&gLevelRemoteDiscoveryFlags))[selectedTv] != 0) {
            remainingCount = remainingCount - 1;
        }
    } while (remainingCount != 0);
    return selectedTv;
}
}

// --- map_choose_shortest_turn_direction ---
// gob_work7 holds a 24-bit value with a signed 8-bit direction above it.
extern "C" {
void map_choose_shortest_turn_direction(void *object) {
    auto *gob = static_cast<GXObject *>(object);
    const auto set_direction = [&](unsigned direction) {
        gob->gob_work7 = static_cast<int32_t>((gob->gob_work7 & 0xffffff) | (direction << 24));
    };
    int diff;
    int distance;
    if (gob->gob_work5 == gob->gob_work6) {
        set_direction(0);
        return;
    }
    diff = gob->gob_work6 - gob->gob_work5;
    if (diff < 0)
        distance = -diff;
    else
        distance = diff;
    if (distance > 4) {
        distance = 4 - distance % 4;
        diff = diff > 0 ? -distance : distance;
    }
    if (diff < 0)
        set_direction(0xff);
    else
        set_direction(1);
}
}

// --- map_count_available_tvs ---
typedef unsigned int uint;
typedef unsigned long long ulonglong;
extern "C" {
uint map_count_available_tvs(void) {
    uint availableTvCount;
    int flagIndex;
    ulonglong reservedResultBits;
    availableTvCount = 0;
    flagIndex = 0;
    reservedResultBits = 0;
    do {
        if (((unsigned char *)((char *)&gLevelRemoteDiscoveryFlags))[flagIndex] != 0) {
            availableTvCount = availableTvCount + 1;
        }
        flagIndex = flagIndex + 1;
    } while (flagIndex < 0x90);
    return (uint)(reservedResultBits | (ulonglong)availableTvCount);
}
}

// --- map_draw_player_transition_sprite ---
extern "C" {

extern int gLevelMapPlayerTransitionScale;

void map_draw_player_transition_sprite(int x, int y) {
    GXObject local;

    local.gob_xpos = x;
    local.gob_ypos = y;
    local.gob_currentFrameIndex = 0;
    local.set_load_data(gScriptCurrentGlob);
    local.gob_flags = 0;
    local.gob_xScale = gLevelMapPlayerTransitionScale;
    local.gob_yScale = gLevelMapPlayerTransitionScale;
    local.gob_currentFrameGroup = 0x1e;
    local.gob_angle = ((gLevelTransitionProxyCoordinates[6][1] * 0x57) << 0x10) & 0xff0000;
    local.gob_rect = 0;
    local.set_plut(nullptr);
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(&local));
}
}

// --- map_find_flagged_tv ---
extern "C" {
GXObject *map_find_flagged_tv(void) {
    ObjectList *list;
    GXObject *gob;
    for (list = gLevelObjectLists; list < &gLevelObjectLists[10]; list++)
        for (gob = static_cast<GXObject *>(gex::list_pointer(list, 0)); gex::list_pointer(gob, 0);
             gob = static_cast<GXObject *>(gex::list_pointer(gob, 0)))
            if (gob->gob_type == 0xdc && (gob->gob_work3 & 0x80000000))
                return gob;
    return 0;
}
}

// --- map_find_other_hub_tv ---
extern "C" {
GXObject *map_find_other_hub_tv(void) {
    ObjectList *list = gLevelObjectLists;
    do {
        GXObject *gob = static_cast<GXObject *>(gex::list_pointer(list, 0));
        while (gex::list_pointer(gob, 0)) {
            if (gob->gob_type == 0xdc) {
                int objectLevel = gob->gob_work1;
                int currentLevel = gCurrentLevelIndex;
                if (objectLevel != currentLevel && objectLevel >= 0x31 && objectLevel <= 0x36)
                    return gob;
            }
            gob = static_cast<GXObject *>(gex::list_pointer(gob, 0));
        }
        ++list;
    } while (list != gLevelObjectLists + 10);
    return 0;
}
}

// --- map_find_remote_by_id ---
extern "C" {

GXObject *map_find_remote_by_id(unsigned int remoteId) {
    ObjectList *list = gLevelObjectLists;
    GXObject *gob;
    do {
        for (gob = static_cast<GXObject *>(gex::list_pointer(list, 0)); gex::list_pointer(gob, 0);
             gob = static_cast<GXObject *>(gex::list_pointer(gob, 0)))
            if (gob->gob_type == 0x10e && (static_cast<uint32_t>(gob->gob_work1) >> 16) == remoteId)
                return gob;
        ++list;
    } while (list != gLevelObjectLists + 10);
    return 0;
}
}

// --- map_get_tv_slot_number ---
extern "C" {
extern int map_advance_to_available_tv(int, int);
int map_get_tv_slot_number(GXObject *mapObject, int tvId) {
    int i = 0, slotNumber = 0;
    int availableTvId = map_advance_to_available_tv(0, mapObject->gob_work1 + 1);
    for (i = 0; i < mapObject->gob_work7; i++) {
        slotNumber++;
        if (availableTvId == tvId)
            return slotNumber;
        availableTvId = map_advance_to_available_tv(availableTvId, 1);
    }
    return 0;
}
}

// --- map_get_tv_slot_x_position ---
extern "C" int map_advance_to_available_tv(int, int);
extern "C" int map_get_tv_slot_x_position(GXObject *gob, int tvId) {
    int slotX = (4 - gob->gob_work2) * 0x280000;
    int availableTvId = map_advance_to_available_tv(0, gob->gob_work1 + 1);
    int i = 0;
    if (gob->gob_work7 > 0) {
        do {
            slotX += 0x280000;
            if (availableTvId == tvId)
                return slotX;
            availableTvId = map_advance_to_available_tv(availableTvId, 1);
            i++;
        } while (i < gob->gob_work7);
    }
    return 0;
}

// --- map_player_clid ---
extern "C" {
extern "C" void MapPlayerClid() {}
}

// --- map_pop_pending_remote_reward ---
extern "C" {

unsigned int map_pop_pending_remote_reward(void) {
    int i;
    unsigned int rewardStatus;
    i = 0;
    do {
        rewardStatus = object256_draw_palette_table[i];
        if ((rewardStatus & 0xff) != 4 && (rewardStatus & 0xff) != 3) {
            object256_draw_palette_table[i] = 4;
            return rewardStatus;
        }
        i++;
    } while (i < 6);
    i = 0;
    do {
        rewardStatus = object256_draw_palette_table[i];
        if ((unsigned char)rewardStatus == 3) {
            object256_draw_palette_table[i] = 4;
            return rewardStatus;
        }
        i++;
    } while (i < 6);
    return 4;
}
}

// --- map_resolve_player_tv_destination ---
extern "C" {
GXObject *RemoteFindWithLevel(int level);
GXObject *GOB_FindWithWork0(int type, int work);
GXObject *map_find_flagged_tv(void);
GXObject *GOB_FindFirstWithType(int type);
extern char kStrLevelMapCouldnTFindTvLevel[];
int map_resolve_player_tv_destination(GXObject *player, int frame);
}

int map_resolve_player_tv_destination(GXObject *player, int frame) {
    GXObject *tvObject;
    GXObject *doorObject;
    int doorId;

    if (frame != 0) {
        tvObject = GOB_FindWithWork0(0xdc, frame);
    } else {
        tvObject = RemoteFindWithLevel(gCurrentLevelId);
        if (tvObject == 0)
            tvObject = RemoteFindWithLevel(0x37);
    }
    if (tvObject == 0) {
        assert_fail(reinterpret_cast<const char *>(kStrLevelMapCouldnTFindTvLevel), gCurrentLevelId);
        tvObject = map_find_flagged_tv();
        if (tvObject == 0) {
            tvObject = GOB_FindFirstWithType(0xdc);
        }
    }
    doorObject = 0;
    doorId = tvObject->gob_work7;
    if (doorId <= 0) {
        doorId = tvObject->gob_work4;
        if (doorId <= 0) {
            doorId = tvObject->gob_work5;
        }
    }
    if (doorId > 0)
        doorObject = GOB_FindWithWork0(0xdd, doorId);
    if (doorObject == 0) {
        doorObject = tvObject;
    }
    player->gob_xpos = doorObject->gob_xpos;
    player->gob_ypos = doorObject->gob_ypos;
    return tvObject->gob_work0;
}

// --- map_select_only_available_branch ---
extern "C" GXObject *GOB_FindWithWork0(int, int);

extern "C" void map_select_only_available_branch(GXObject *branchObject, const GXObject *tvObject,
                                                 int excludedLevelId) {
    GXObject *object;
    int candidate;
    int selected;
    int index;
    selected = 0;
    if (tvObject->gob_work0 == (branchObject->gob_work1 & 0xffff)) {
        branchObject->gob_work1 = branchObject->gob_work1 & 0xffff;
        return;
    }
    index = 0;
    do {
        switch (index) {
        case 0:
            candidate = tvObject->gob_work4;
            break;
        case 1:
            candidate = tvObject->gob_work5;
            break;
        case 2:
            candidate = tvObject->gob_work6;
            break;
        case 3:
            candidate = tvObject->gob_work7;
            break;
        }
        if (candidate > 0) {
            object = GOB_FindWithWork0(0xdd, candidate);
            if (excludedLevelId != object->gob_work1) {
                object = GOB_FindWithWork0(0xdc, object->gob_work1);
                if ((object->gob_work3 & 0x200) == 0 || (gLevelRemoteCollectionFlags[object->gob_work1] & 1) != 0) {
                    // Only automate a turn when exactly one eligible branch remains.
                    if (selected > 0) {
                        selected = 0;
                        break;
                    }
                    selected = candidate;
                }
            }
        }
        index = index + 1;
    } while (index < 4);
    branchObject->gob_work1 = (branchObject->gob_work1 & 0xffff) | (selected << 16);
}

// --- map_select_walk_animation_for_direction ---
extern "C" {

void map_select_walk_animation_for_direction(GXObject *gob, int x, int y) {
    int absX = x;
    if (absX < 0)
        absX = -absX;
    int absY = y;
    if (absY < 0)
        absY = -absY;
    int halfMaxDelta = absY;
    if (absY <= absX)
        halfMaxDelta = absX;
    halfMaxDelta >>= 1;
    if (absX < halfMaxDelta) {
        if (y <= 0) {
            gob->gob_currentFrameGroup = 0x1a;
            gob->gob_work2 = 10;
            gob->gob_work6 = 0;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
        } else {
            gob->gob_currentFrameGroup = 0x1b;
            gob->gob_work2 = 10;
            gob->gob_work6 = 4;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
        }
        gLevelMapPlayerPathSpeed = 4;
        return;
    }
    if (absY < halfMaxDelta) {
        gob->gob_currentFrameGroup = 0x1c;
        gob->gob_work2 = 10;
        if (x <= 0) {
            gob->gob_work6 = 6;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
        } else {
            gob->gob_work6 = 2;
            gob->gob_xScale = -gex::level_transition_player_proxy().gob_xScale;
        }
        gLevelMapPlayerPathSpeed = 4;
        return;
    }
    if (x > 0 && y < 0) {
        gob->gob_currentFrameGroup = 0x17;
        gob->gob_work2 = 10;
        gob->gob_xScale = -gex::level_transition_player_proxy().gob_xScale;
        gob->gob_work6 = 1;
        gLevelMapPlayerPathSpeed = 2;
        return;
    }
    if (x < 0 && y > 0) {
        gob->gob_currentFrameGroup = 0x16;
        gob->gob_work2 = 10;
        gob->gob_work6 = 5;
        gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
        gLevelMapPlayerPathSpeed = 2;
        return;
    }
    if (x > 0 && y > 0) {
        gob->gob_currentFrameGroup = 0x16;
        gob->gob_work2 = 10;
        gob->gob_xScale = -gex::level_transition_player_proxy().gob_xScale;
        gob->gob_work6 = 3;
        gLevelMapPlayerPathSpeed = 2;
        return;
    }
    gob->gob_currentFrameGroup = 0x17;
    gob->gob_work2 = 10;
    gob->gob_work6 = 7;
    gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
    gLevelMapPlayerPathSpeed = 2;
}
}

// --- map_step_player_along_motion_path ---
extern "C" void map_step_player_along_motion_path(GXObject *object, int stepCount) {
    const uint8_t *pathCursor = object->path_cursor();
    int deltaX, deltaY;
    unsigned int reversePath;
    const uint8_t *alternatePathCursor;
    if (stepCount != 0) {
        do {
            reversePath = (unsigned int)object->gob_work7 & 8;
            deltaX = pathCursor[0];
            if (reversePath != 0) {
                deltaY = pathCursor[1];
                pathCursor = pathCursor - 2;
            } else {
                deltaY = pathCursor[1];
                pathCursor = pathCursor + 2;
            }
            if (deltaX == 0x81) {
                object->gob_flags2 = object->gob_flags2 | 0x20;
                alternatePathCursor = object->path_start();
                if (reversePath != 0) {
                    alternatePathCursor =
                        alternatePathCursor + (alternatePathCursor[0] | (unsigned(alternatePathCursor[1]) << 8));
                    deltaX = alternatePathCursor[0];
                    deltaY = alternatePathCursor[1];
                    pathCursor = alternatePathCursor - 2;
                } else {
                    deltaX = alternatePathCursor[4];
                    deltaY = alternatePathCursor[5];
                    alternatePathCursor = alternatePathCursor + 4;
                    pathCursor = alternatePathCursor + 2;
                }
                if ((object->gob_work7 & 1) != 0) {
                    object->set_path_cursor(alternatePathCursor);
                    object->gob_newState = object->gob_state + 1;
                    return;
                }
            }
            gex::add_path_delta(&object->gob_xpos, deltaX, reversePath != 0);
            gex::add_path_delta(&object->gob_ypos, deltaY, reversePath != 0);
            stepCount = stepCount - 1;
        } while (stepCount != 0);
    }
    object->set_path_cursor(pathCursor);
}

// --- map_step_turn_animation ---

extern "C" void map_step_turn_animation(GXObject *gob) {
    int nextDirection;
    if (gob->gob_work6 != gob->gob_work5) {
        nextDirection = gob->gob_work5 + (gob->gob_work7 >> 24);
        gob->gob_work5 = nextDirection;
        if (nextDirection > 8)
            gob->gob_work5 = nextDirection - 8;
        switch (gob->gob_work5) {
        case 0:
            gob->gob_currentFrameGroup = 0x1a;
            gob->gob_work2 = 10;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
            return;
        case 1:
            gob->gob_currentFrameGroup = 0x17;
            gob->gob_work2 = 10;
            gob->gob_xScale = -gex::level_transition_player_proxy().gob_xScale;
            return;
        case 2:
            gob->gob_currentFrameGroup = 0x1c;
            gob->gob_work2 = 10;
            gob->gob_xScale = -gex::level_transition_player_proxy().gob_xScale;
            return;
        case 3:
            gob->gob_currentFrameGroup = 0x16;
            gob->gob_work2 = 10;
            gob->gob_xScale = -gex::level_transition_player_proxy().gob_xScale;
            return;
        case 4:
            gob->gob_currentFrameGroup = 0x1b;
            gob->gob_work2 = 10;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
            return;
        case 5:
            gob->gob_currentFrameGroup = 0x16;
            gob->gob_work2 = 10;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
            return;
        case 6:
            gob->gob_currentFrameGroup = 0x1c;
            gob->gob_work2 = 10;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
            return;
        case 7:
            gob->gob_currentFrameGroup = 0x17;
            gob->gob_work2 = 10;
            gob->gob_xScale = gex::level_transition_player_proxy().gob_xScale;
        }
    }
}
