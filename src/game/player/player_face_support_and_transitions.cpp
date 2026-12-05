#include "gex/game/collision_api.h"
#include "gex/engine/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/collision.h"

#include "gex/engine/globals.h"

// --- player_face_turn ---
extern "C" {

int abs(int);
void player_follow_best_face_crawl_support(GXObject *gex);
int player_has_full_face_crawl_support_bottom(GXObject *gex);
void InitPlayerFaceCrawlToAir(GXObject *gex);
void PlayerFaceTurn(GXObject *gex) {
    int angleDifference;
    int step;
    player_follow_best_face_crawl_support(gex);
    if (!gex->gob_work0) {
        if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01])
            gPlayerFaceCrawlTargetAngle = 0x400000;
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00])
            gPlayerFaceCrawlTargetAngle = 0xc00000;
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03])
            gPlayerFaceCrawlTargetAngle = 0x800000;
        else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02])
            gPlayerFaceCrawlTargetAngle = 0;
    }
    angleDifference = gPlayerFaceCrawlTargetAngle - gex->gob_angle;
    step = abs(angleDifference);
    if (step > 0x800000)
        angleDifference = -angleDifference;
    step = step < 0x100000 ? step : 0x100000;
    if (angleDifference > 0)
        gex->gob_angle += step;
    else
        gex->gob_angle -= step;
    gex->gob_angle &= 0xff0000;
    if (!player_has_full_face_crawl_support_left(reinterpret_cast<GXObject *>(gex)))
        gex->gob_xpos += 0x40000;
    if (!player_has_full_face_crawl_support_right(reinterpret_cast<GXObject *>(gex)))
        gex->gob_xpos -= 0x40000;
    if (!player_has_full_face_crawl_support_top(reinterpret_cast<GXObject *>(gex)))
        gex->gob_ypos += 0x40000;
    if (!player_has_full_face_crawl_support_bottom(gex))
        gex->gob_ypos -= 0x40000;
    if (!(gex->gob_angle & 0x3f0000) && !player_check_face_crawl_support(reinterpret_cast<void **>(gex)))
        InitPlayerFaceCrawlToAir(gex);
    if (gex->gob_angle == gPlayerFaceCrawlTargetAngle)
        InitPlayerFaceStick(gex);
    gPlayerPlayerFaceActionsDamageStateFlag = 1;
}
}

// --- player_face_unspin ---
extern "C" {

void player_follow_best_face_crawl_support(GXObject *);
void InitPlayerFaceCrawlToAir(GXObject *);
void InitPlayerFaceTongueLash(GXObject *);

void PlayerFaceUnspin(GXObject *player) {
    player_follow_best_face_crawl_support(player);

    if (gPlayerButtonUnk10 != 0 || reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] != 0) {
        player->gob_angle = (player->gob_angle + 0x200000) & 0xc00000;
        player->gob_angle = player_get_face_crawl_input_angle(player);
        InitPlayerFaceCrawlToAir(player);
        return;
    }

    if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x13] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x15] == 0) {
        player->gob_angle = (player->gob_angle + 0x200000) & 0xc00000;
        player->gob_angle = player_get_face_crawl_input_angle(player);
        InitPlayerFaceTongueLash(player);
        return;
    }

    gPlayerPlayerSideCrawlAttacksStateFlag = 1;
    player->gob_angle = gPlayerFaceSpinAngle;
    player->gob_work0 += 0x8000;
    if (player->gob_work0 >= 0x10000) {
        player->gob_work0 -= 0x10000;
        player->gob_currentFrameIndex++;
        if (player->gob_currentFrameIndex > 7)
            InitPlayerFaceStick(player);
        else
            PlayerBreakSomething(player);
    }

    gPlayerPlayerFaceActionsDamageStateFlag = 1;
}
}

// --- player_face_wiggle ---
extern "C" {
extern "C" void PlayerFaceWiggle() {}
}

// --- player_follow_best_face_crawl_support ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void player_clear_face_crawl_support_samples();
void player_sample_object_face_crawl_support(GXObject *, GXObject *);
int player_count_face_crawl_support_samples();
void player_sample_tile_face_crawl_support(GXObject *);
int TILES_CheckXTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));

extern int gPlayerFaceSupportLastUpdateFrame;

void player_follow_best_face_crawl_support(GXObject *player) {
    GXObject *firstObject = static_cast<GXObject *>(gPlayerPlayerFaceSupportTransitionsPointerSlot2);
    GXObject *secondObject = static_cast<GXObject *>(gPlayerPlayerFaceSupportTransitionsPointer);
    int firstSupportCount = 0;
    int supportSampleCount = 0;
    if (((gPlayerPlayerFaceSupportTransitionsPointerSlot2 != 0) || (gPlayerPlayerFaceSupportTransitionsPointer != 0)) &&
        (gGameFrameCounter != gPlayerFaceSupportLastUpdateFrame)) {
        gPlayerFaceSupportLastUpdateFrame = gGameFrameCounter;
        if (gPlayerPlayerFaceSupportTransitionsPointerSlot2 != 0) {
            player_clear_face_crawl_support_samples();
            player_sample_object_face_crawl_support(player, firstObject);
            firstSupportCount = player_count_face_crawl_support_samples();
        }
        if (secondObject != 0) {
            player_clear_face_crawl_support_samples();
            player_sample_object_face_crawl_support(player, secondObject);
            supportSampleCount = player_count_face_crawl_support_samples();
        }
        player_clear_face_crawl_support_samples();
        player_sample_tile_face_crawl_support(player);
        int32_t tileSupportCount = player_count_face_crawl_support_samples();
        GXObject *selectedObject = firstObject;
        if ((firstObject != 0) && (secondObject != 0) &&
            (selectedObject = secondObject, supportSampleCount < firstSupportCount))
            selectedObject = firstObject;
        if (tileSupportCount > static_cast<int32_t>(firstSupportCount))
            selectedObject = 0;
        if (selectedObject != 0) {
            int dy = selectedObject->gob_ypos - selectedObject->gob_yold;
            int dx = selectedObject->gob_xpos - selectedObject->gob_xold;
            player->gob_xpos += dx;
            TILES_CheckXTileClid(gBlockAnims, player, 0);
            player->gob_ypos = static_cast<int32_t>(player->gob_ypos + dy);
            TILES_CheckYTileClid(gBlockAnims, player, 0);
        }
    }
}
}

// --- player_go_thru_tube ---
extern "C" int gPlayerTubeDirectionTable[];
#define DIR_TABLE (gPlayerTubeDirectionTable)
extern "C" void PlayerGoThruTube(GXObject *player) {
    gCameraPlayerDeadZoneLeft = 0x9f0000;
    gCameraPlayerDeadZoneRight = 0xa10000;
    gCameraPreviousRightwardDeadZoneLeft = 0x9f0000;
    gCameraPreviousRightwardDeadZoneRight = 0xa10000;
    gCameraPreviousLeftwardDeadZoneLeft = 0x9f0000;
    gCameraPreviousLeftwardDeadZoneRight = 0xa10000;
    gCameraPlayerDeadZoneTop = 0x770000;
    gCameraPlayerDeadZoneBottom = 0x790000;
    VFX_Play(0x49);

    int direction;
    int isExiting = 0;
    if (player->gob_work0 != 0) {
        int tileAttributeId = M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos, player->gob_ypos);
        switch (tileAttributeId) {
        case 0x58:
        case 0x59:
        case 0x5a:
        case 0x5b:
            direction = tileAttributeId - 0x58;
            break;
        case 0x5c:
        case 0x5d:
        case 0x5e:
        case 0x5f:
            direction = tileAttributeId - 0x5c;
            if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] && player->gob_work1 != 1) {
                if (M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos - 0x200000, player->gob_ypos) == 0x58)
                    direction = 0;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] && player->gob_work1 != 0) {
                if (M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos + 0x200000, player->gob_ypos) == 0x59)
                    direction = 1;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x02] && player->gob_work1 != 3) {
                if (M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos, player->gob_ypos - 0x200000) == 0x5a)
                    direction = 2;
            } else if (reinterpret_cast<unsigned char *>(&gInputControllers)[0x03] && player->gob_work1 != 2) {
                if (M1_GetBlockAttributeIDAtPos(gBlockAnims, player->gob_xpos, player->gob_ypos + 0x200000) == 0x5b)
                    direction = 3;
            }
            break;
        case 0x60:
            direction = player->gob_work1;
            break;
        case 0x74:
        case 0x75:
        case 0x76:
        case 0x77:
            direction = tileAttributeId - 0x74;
            break;
        default:
            SND_PlayObSound(player, 0xed, 0x80, 0x60);
            direction = player->gob_work1;
            isExiting = 1;
            player->gob_xVel = DIR_TABLE[direction * 5];
            player->gob_yVel = DIR_TABLE[direction * 5 + 1];
            player->gob_xAccl = 0;
            player->gob_newState = 0x10;
            break;
        }
    } else {
        player->gob_work0 = 1;
        direction = player->gob_work1;
    }
    if ((gGameFrameCounter & 7) == 0)
        snd_play_object_sound_default(reinterpret_cast<void **>(player), 0xee);
    int oldDirection = player->gob_work1;
    if (direction != oldDirection) {
        int x = player->gob_xpos & 0x1f0000;
        int y = player->gob_ypos & 0x1f0000;
        if (x < 0xc0000 || x > 0x140000 || y < 0xc0000 || y > 0x140000)
            direction = oldDirection;
    }
    int *directionData = DIR_TABLE + direction * 5;
    player->gob_xpos += directionData[0];
    player->gob_ypos += directionData[1];
    player->gob_xScale = directionData[2];
    player->gob_yScale = directionData[3];
    player->gob_angle = directionData[4];
    if (direction == oldDirection)
        ++player->gob_currentFrameIndex;
    else
        player->gob_currentFrameIndex = -1;
    player->gob_work1 = direction;
    if (isExiting)
        player->gob_angle = 0;
}

// --- player_handle_special_transition_input_and_contacts ---
extern "C" {

void collision_processing(GXObject *);

void player_handle_special_transition_input_and_contacts(void) {
    if (gLevelPlayerFaceSupportTransitionsStateFlag == 0 && gCurrentLevelIndex != 0x44 && gCurrentLevelIsBonus == 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] != 0 &&
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x07] == 0 &&
        (kPlayerMotionStateFlags[gPlayerObject->gob_state] & 0xc) == 0 && gLevelDrawListsKeepAlive != 0) {
        player_state_transition_value = 1;
        gLevelPlayerFaceSupportTransitionsStateFlag = (gPlayerStateTileOffsets[gPlayerObject->gob_state] == 0) ? 1 : 2;
        gGameWorldFreezeCount = gGameWorldFreezeCount + 1;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] = 0;
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x0a] = 0;
        SND_PlayObSound(gPlayerObject, 0x8b, 0x80, 0x60);
        gPlayerPendingPickupType = gPlayerPendingContactHudIcon;
    }
    if ((kPlayerMotionStateFlags[gPlayerObject->gob_state] & 8) != 0) {
        collision_processing(gPlayerObject);
    }
}
}

// --- player_has_full_face_crawl_support_bottom ---
extern "C" {
int player_has_full_face_crawl_support_bottom(GXObject *player) {
    int count, i;
    player_collect_face_crawl_support_samples(player);
    count = ((player->gob_angle + 0x200000) & 0x400000) ? 4 : 3;
    for (i = 0; i < count; i++)
        if (!gPlayerPlayerAirborneFaceCrawlTable[i])
            return 0;
    return 1;
}
}

// --- player_has_full_face_crawl_support_left ---
extern "C" {

extern "C" int player_has_full_face_crawl_support_left(GXObject *player) {
    player_collect_face_crawl_support_samples(player);
    int limit = ((player->gob_angle + 0x200000) & 0x400000) == 0 ? 4 : 3;
    [[maybe_unused]] int i, j;
    for (i = 0, j = 0; j < limit; j++, i++) {
        if (gPlayerPlayerAirborneFaceCrawlTableSlot2[j] == 0)
            return 0;
    }
    return 1;
}
}

// --- player_has_full_face_crawl_support_right ---

extern "C" int player_has_full_face_crawl_support_right(GXObject *player) {
    player_collect_face_crawl_support_samples(player);
    int n = (((player->gob_angle + 0x200000) & 0x400000) == 0) ? 4 : 3;
    for (int i = 0; i < n; i++) {
        if (gPlayerPlayerAirborneFaceCrawlTableSlot3[i] == 0)
            return 0;
    }
    return 1;
}

// --- player_has_overhead_collision ---
extern "C" {
int player_has_overhead_collision(GXObject *gob) {
    AngleEdges edges;
    int y;
    if (CLD_ComputeAngleEdges(gob, &edges)) {
        y = gob->gob_ypos - 0x300000;
        if (!(GetTileFlagsAtPosition(edges.left + 0x100000, y) & 0x80000000) &&
            !(GetTileFlagsAtPosition(edges.right - 0x100000, y) & 0x80000000) &&
            !(GetTileFlagsAtPosition(gob->gob_xpos, y) & 0x80000000))
            return 0;
    }
    return 1;
}
}

// --- player_init_fall ---
extern "C" {

void PlayerFall(GXObject *);

void player_init_fall(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_state = 0xd;
    player->gob_work1 = 2;
    int maxHorizontalSpeed = gPlayerMaximumHorizontalSpeed;
    player->gob_yAccl = 0x14000;
    player->gob_maxxVel = maxHorizontalSpeed;
    player->gob_work0 = 1;
    player->gob_yAccl = 0x14000;
    player->gob_maxyVel = 0xe0000;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
    int isDemoMode = gDemoShowing;
    reinterpret_cast<unsigned char *>(&gInputControllers)[0x14] = 0;
    if (isDemoMode != 0) {
        PlayerFall(player);
    }
}
}

// --- player_init_falling_motion ---

extern "C" void player_init_falling_motion(GXObject *player) {
    GOB_ResetState(reinterpret_cast<GXObject *>(player));
    player->gob_currentFrameIndex = 0;
    player->gob_work0 = 0;
    player->gob_state = 0x10;
    player->gob_currentFrameGroup = 0x30;
    player->gob_work1 = 0x14;
    int maximumHorizontalSpeed = gPlayerMaximumHorizontalSpeed;
    player->gob_yAccl = 0x14000;
    player->gob_maxyVel = 0xe0000;
    player->gob_maxxVel = maximumHorizontalSpeed;
    GOB_KeepOutOfTiles(reinterpret_cast<GXObject *>(player));
}

// --- player_init_inside_corner_turn ---
extern "C" unsigned char gPlayerFaceSupportProbeOffsets;

extern "C" void PlayerSideInside90Trans(GXObject *gex);

extern "C" int gPlayerPlatformInsideCornerYMotionRowByFacing[];

extern "C" void player_init_inside_corner_turn(GXObject *gex, int xMode, int yMode) {
    GOB_ResetState(reinterpret_cast<GXObject *>(gex));

    gex->gob_state = 0x42;
    gex->gob_currentFrameGroup = 0x51;

    unsigned int direction =
        (((unsigned int)gex->gob_flags & 0x80000000) ? 8 : 0) | ((unsigned int)(gex->gob_angle >> 0x15));

    gex->gob_work0 = 0;
    gex->gob_currentFrameIndex = 0;

    if (xMode == 1) {
        int v = gex->gob_xpos;
        gex->gob_xpos = v & 0xffe00000;
        gex->gob_xpos =
            gex::byte_offset_ref<int>((char *)&kPlayerCornerOffsetsByFacing + direction * 8) | (v & 0xffe00000);
    }

    if (yMode == 1) {
        int v = gex->gob_ypos;
        gex->gob_ypos = v & 0xffe00000;
        gex->gob_ypos = gex::byte_offset_ref<int>((char *)&gPlayerInsideCornerStartYOffsetByFacing + direction * 8) |
                        (v & 0xffe00000);
    }

    gex->gob_xpos =
        gex->gob_xpos +
        gex::byte_offset_ref<int>(
            (char *)&gPlayerFaceSupportProbeOffsets +
            gex::byte_offset_ref<int>((char *)&gPlayerPlatformInsideCornerXMotionRowByFacing + direction * 8) * 0x14);
    gex->gob_ypos =
        gex->gob_ypos +
        gex::byte_offset_ref<int>(
            (char *)&gPlayerFaceSupportProbeOffsets +
            gex::byte_offset_ref<int>((char *)&gPlayerPlatformInsideCornerYMotionRowByFacing + direction * 8) * 0x14);

    gex->gob_work4 = xMode;
    gex->gob_work5 = yMode;

    PlayerSideInside90Trans(gex);
}
