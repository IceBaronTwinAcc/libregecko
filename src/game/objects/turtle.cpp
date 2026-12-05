#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

namespace {
GXObject *&object_turtle_pointer() {
    return *reinterpret_cast<GXObject **>(&::gObjectTurtlePointer);
}
GXObject *&boss_pointer() {
    return *reinterpret_cast<GXObject **>(&::gObjectBossPointer);
}
} // namespace

// --- turtle_boss_choose_attack_from_player_offset ---
extern "C" {
extern int gTurtleBossAttackSelectionTick;
extern int gTurtleBossTargetSector;
extern int gTurtleBossAttackCurveType;
extern int gTurtleBossAttackOffsetX;
extern int gTurtleBossAttackOffsetY;
extern int gTurtleBossAttackX[5], gTurtleBossAttackY[5];

void turtle_boss_choose_attack_from_player_offset(GXObject *gob) {
    int hotspotX;
    int hotspotY;
    int dx = gPlayerObject->gob_xpos - gob->gob_xpos;
    int dy = gPlayerObject->gob_ypos - gob->gob_ypos;

    ++gTurtleBossAttackSelectionTick;
    if (gTurtleBossAttackSelectionTick % 4) {
        if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, 0, &hotspotX, &hotspotY)) {
            dx -= hotspotX;
            dy -= hotspotY;
        }
        if (dy > -0x200000 && dy < 0x200000) {
            gTurtleBossAttackCurveType = 1;
        } else if (dy < -0x200000) {
            gTurtleBossAttackCurveType = 2;
        } else if (dy > 0x200000 && ((gob->gob_flags & 0x80000000u) ? dx < -0x400000 : dx > 0x400000)) {
            gTurtleBossAttackCurveType = 3;
        } else {
            gTurtleBossAttackCurveType = 4;
        }
    } else {
        ++gTurtleBossTargetSector;
        if (gTurtleBossTargetSector > 4)
            gTurtleBossTargetSector = 1;
        gTurtleBossAttackCurveType = gTurtleBossTargetSector;
    }

    gTurtleBossAttackOffsetX = (gob->gob_flags & 0x80000000u)
                                   ? -(gTurtleBossAttackX[gTurtleBossAttackCurveType] * 0x10000)
                                   : (gTurtleBossAttackX[gTurtleBossAttackCurveType] * 0x10000);
    gTurtleBossAttackOffsetY = gTurtleBossAttackY[gTurtleBossAttackCurveType] * 0x10000;
}
}

// --- turtle_boss_extend_head_along_attack_curve ---
extern "C" {

extern int gTurtleBossAttackOffsetY;
extern int gTurtleBossAttackOffsetX;

int turtle_boss_get_attack_curve_offset(int d);
void math_rescale_vector_components(int *dx, int *dy);
int turtle_boss_lookup_heading_with_quarter_turn(int dx, int dy);
int math_rotate_angle_back_half_turn(int angle);
void turtle_boss_extend_head_along_attack_curve(GXObject *gob) {
    int hx;
    int hy;
    int dx;
    int dy;
    int a;
    int b;
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gob->gob_oldFlags = gob->gob_flags;
    gob->gob_oldGroup = gob->gob_currentFrameGroup;
    gob->gob_oldIndex = gob->gob_currentFrameIndex;
    gob->gob_leftEdge = 0;
    gob->gob_rightEdge = 0;
    gob->gob_topEdge = 0;
    gob->gob_bottomEdge = 0;
    gob->gob_flags2 = (gob->gob_flags2 & ~0x200u) | ((gob->gob_flags2 & 0x100u) << 1);
    gob->gob_flags2 &= ~0x100u;
    if (!OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gob))) {
        gob->gob_flags2 = object_turtle_pointer()->gob_flags2;
        if (gRemoteCollectionTimer) {
            gTurtleBossAttackPhase = 2;
            gRemoteCollectionTimer = 0;
        }
        if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(object_turtle_pointer()), 0, 0, &hx, &hy)) {
            a = gTurtleBossAttackOffsetX * gTurtleBossHeadExtensionProgress / 8;
            b = gTurtleBossAttackOffsetY * gTurtleBossHeadExtensionProgress / 8;
            hx += object_turtle_pointer()->gob_xpos;
            hy += object_turtle_pointer()->gob_ypos;
            if (gTurtleBossAttackOffsetY != 0x640000) {
                gob->gob_xpos = a + hx;
                if (object_turtle_pointer()->gob_flags & 0x80000000)
                    gob->gob_ypos = (turtle_boss_get_attack_curve_offset(-a >> 16) << 16) + hy;
                else
                    gob->gob_ypos = (turtle_boss_get_attack_curve_offset(a >> 16) << 16) + hy;
            } else {
                gob->gob_ypos = hy + b;
                if (object_turtle_pointer()->gob_flags & 0x80000000)
                    gob->gob_xpos = hx - (turtle_boss_get_attack_curve_offset(b >> 16) << 16);
                else
                    gob->gob_xpos = (turtle_boss_get_attack_curve_offset(b >> 16) << 16) + hx;
            }
            if (gob->gob_xold != gob->gob_xpos) {
                dx = gob->gob_xpos - gob->gob_xold;
                dy = gob->gob_ypos - gob->gob_yold;
                math_rescale_vector_components(&dx, &dy);
                if (object_turtle_pointer()->gob_flags & 0x80000000) {
                    if (gTurtleBossAttackPhase == 1)
                        gob->gob_angle =
                            math_rotate_angle_back_half_turn(turtle_boss_lookup_heading_with_quarter_turn(dx, dy));
                    else
                        gob->gob_angle = turtle_boss_lookup_heading_with_quarter_turn(dx, dy);
                } else {
                    if (gTurtleBossAttackPhase == 1)
                        gob->gob_angle = turtle_boss_lookup_heading_with_quarter_turn(dx, dy);
                    else
                        gob->gob_angle =
                            math_rotate_angle_back_half_turn(turtle_boss_lookup_heading_with_quarter_turn(dx, dy));
                }
            }
        }
        if (gob->gob_f114 == -1)
            gob->gob_f110 = 0;
        gob->gob_f114 = -1;
    }
}
}

// --- turtle_boss_get_attack_curve_offset ---
extern "C" {
extern int gTurtleBossAttackCurveType;

int turtle_boss_get_attack_curve_offset(int progress) {
    if (gTurtleBossAttackCurveType == 1) {
        return ((200 - progress) * progress * 4) / 1000;
    }
    if (gTurtleBossAttackCurveType == 3) {
        return ((180 - progress) * progress) / 45 + ((progress - 150) * progress * 4) / 270;
    }
    if (gTurtleBossAttackCurveType == 2) {
        int first = ((140 - progress) * progress) / 120;
        progress = (progress - 180) * progress;
        progress /= 70;
        return progress + first;
    }
    if (gTurtleBossAttackCurveType == 4) {
        int first = ((50 - progress) * progress * 2) / 500;
        progress = (100 - progress) * progress;
        progress *= 6;
        progress /= 250;
        return progress + first;
    }
    return 0;
}
}

// --- turtle_boss_lookup_heading_with_quarter_turn ---
extern "C" {
extern int gTurtleBossHeadingLookupTable[17 * 17];

int turtle_boss_lookup_heading_with_quarter_turn(int xOffset, int yOffset) {
    int idx = ((yOffset >> 16) * 17) + (xOffset >> 16);
    int val = gTurtleBossHeadingLookupTable[idx + 144];

    if ((val + 0x40) > 0xff) {
        return (val - 0xc0) << 16;
    }

    return (val + 0x40) << 16;
}
}

// --- turtle_boss_move_head_toward_target_along_curve ---
extern "C" {
extern int gTurtleBossAttackOffsetY;

int turtle_boss_get_attack_curve_offset(int d);
void math_rescale_vector_components(int *dx, int *dy);
int turtle_boss_lookup_heading_with_quarter_turn(int dx, int dy);
int math_rotate_angle_back_half_turn(int angle);
int turtle_boss_move_head_toward_target_along_curve(GXObject *gob) {
    int targetX;
    int ty;
    int hotspotX;
    int hotspotY;
    int x;
    int y;
    int dx;
    int dy;
    int ax;
    [[maybe_unused]] int by;
    ty = boss_pointer()->gob_ypos;
    targetX = boss_pointer()->gob_xpos;
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gob->gob_oldFlags = gob->gob_flags;
    gob->gob_oldGroup = gob->gob_currentFrameGroup;
    gob->gob_oldIndex = gob->gob_currentFrameIndex;
    gob->gob_leftEdge = 0;
    gob->gob_rightEdge = 0;
    gob->gob_topEdge = 0;
    gob->gob_bottomEdge = 0;
    gob->gob_flags2 = (gob->gob_flags2 & ~0x200u) | ((gob->gob_flags2 & 0x100u) << 1);
    gob->gob_flags2 &= ~0x100u;
    const int removing = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gob));
    if (!removing) {
        gob->gob_flags2 = object_turtle_pointer()->gob_flags2;
        x = object_turtle_pointer()->gob_xpos;
        y = object_turtle_pointer()->gob_ypos;
        if (GOB_GetHotSpot(reinterpret_cast<GXObject *>(object_turtle_pointer()), 0, 0, &hotspotX, &hotspotY)) {
            x = object_turtle_pointer()->gob_xpos + hotspotX;
            y = object_turtle_pointer()->gob_ypos + hotspotY;
        }
        dx = (targetX - x) * gob->gob_work6 / 10;
        dy = (ty - y) * gob->gob_work6 / 10;
        if (gTurtleBossAttackOffsetY != 0x640000) {
            gob->gob_xpos = x + dx;
            if (object_turtle_pointer()->gob_flags & 0x80000000)
                gob->gob_ypos = (turtle_boss_get_attack_curve_offset(-dx >> 16) << 16) + y;
            else
                gob->gob_ypos = (turtle_boss_get_attack_curve_offset(dx >> 16) << 16) + y;
        } else {
            gob->gob_ypos = y + dy;
            if (object_turtle_pointer()->gob_flags & 0x80000000)
                gob->gob_xpos = x - (turtle_boss_get_attack_curve_offset(dy >> 16) << 16);
            else
                gob->gob_xpos = (turtle_boss_get_attack_curve_offset(dy >> 16) << 16) + x;
        }
        if (gob->gob_xold != gob->gob_xpos) {
            ax = gob->gob_xpos - gob->gob_xold;
            ty = gob->gob_ypos - gob->gob_yold;
            math_rescale_vector_components(&ax, &ty);
            if (gTurtleBossAttackPhase == 2)
                gob->gob_angle = turtle_boss_lookup_heading_with_quarter_turn(ax, ty);
            else
                gob->gob_angle = math_rotate_angle_back_half_turn(turtle_boss_lookup_heading_with_quarter_turn(ax, ty));
        }
        const int previousHit = gob->gob_f114;
        if (previousHit == -1)
            gob->gob_f110 = 0;
        gob->gob_f114 = -1;
        return previousHit;
    }
    return removing;
}
}
