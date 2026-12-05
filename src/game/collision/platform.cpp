#include "gex/game/globals.h"
#include "gex/engine/unaligned.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/collision.h"
#include "gex/engine/glob_runtime.h"
#include "gex/engine/quarter_sine.h"
#include "gex/game/collision_api.h"
#include "gex/game/gob.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

#include "gex/game/string_resources.h"

// --- platform_dispatch_player_contact ---
extern "C" {

extern int gCollisionPlatformContactSide;

extern char kStrCollisionPlatformBadContourInObjectTypeLd[];
extern char gCollisionPlatformBelowSurfaceText[], gCollisionPlatformAboveSurfaceText[],
    gCollisionPlatformDebugAssertionText[], gCollisionPlatformContactXText[], gCollisionPlatformContactYText[],
    gCollisionPlatformCollisionFailureText[];
int crt_print_formatted_stdout(const char *, ...);
int CLD_ComputeAngleEdgesWithFrame(AngleEdges *);
void player_try_attach_to_platform_contact(void *, void *, int);
void player_platform_collision_noop_hook();
int TILES_CheckXTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
int TILES_CheckYTileClid(void *, GXObject *, int (*)(GXObject *, unsigned char *));
void platform_resolve_player_crush_contact(void *, void *);
}

static unsigned int CollisionDistance(int value) {
    return value < 0 ? 0U - (unsigned int)value : (unsigned int)value;
}

// Resolve the old-frame left-side contact before the contour test. In the
// Classify the collision before applying platform-height handling.
// The backup source lost the old-frame offsets and replaced every table mask
// with zero, so it could never take this branch.
[[maybe_unused]] static int HandleLeftSideContact(GXObject *platform, CollisionEvent *event) {
    GXObject *other = platform->hit_object();
    if (other != gPlayerObject || !event->code || event->type || !(platform->gob_work7 & 0x80))
        return 0;

    AngleEdges oldOther = {};
    AngleEdges oldPlatform = {};
    oldOther.frame = reinterpret_cast<int *>(GOB_GetOldFrame(other));
    oldPlatform.frame = reinterpret_cast<int *>(GOB_GetOldFrame(platform));
    if (!oldOther.frame || !oldPlatform.frame)
        return 0;
    oldOther.angle = (other->gob_angle + 0x200000) & 0xc00000;
    oldOther.x = other->gob_xold;
    oldOther.y = other->gob_yold;
    oldOther.flipX = (unsigned int)other->gob_oldFlags >> 31;
    oldOther.flipY = ((unsigned int)other->gob_oldFlags >> 30) & 1;
    oldPlatform.angle = (platform->gob_angle + 0x200000) & 0xc00000;
    oldPlatform.x = platform->gob_xold;
    oldPlatform.y = platform->gob_yold;
    oldPlatform.flipX = (unsigned int)platform->gob_oldFlags >> 31;
    oldPlatform.flipY = ((unsigned int)platform->gob_oldFlags >> 30) & 1;
    CLD_ComputeAngleEdgesWithFrame(&oldOther);
    CLD_ComputeAngleEdgesWithFrame(&oldPlatform);

    int highY = event->a.top > event->b.top ? event->a.top : event->b.top;
    int lowY = event->a.bottom < event->b.bottom ? event->a.bottom : event->b.bottom;
    int highX = event->a.left > event->b.left ? event->a.left : event->b.left;
    int lowX = event->a.right < event->b.right ? event->a.right : event->b.right;
    unsigned int bits = (CollisionDistance(highX - lowX) > CollisionDistance(highY - lowY) ? 16 : 0) |
                        (oldOther.bottom > oldPlatform.top ? 0 : 4) | (oldPlatform.bottom > oldOther.top ? 0 : 8) |
                        (oldOther.right <= oldPlatform.left ? 1 : 0) | (oldPlatform.right > oldOther.left ? 0 : 2);
    if (((int *)&gCollisionPlatformContactSide)[bits] != 1)
        return 0;

    int top = event->a.top;
    int *frame = event->a.frame;
    if (frame && (reinterpret_cast<const GXObFrame *>(frame)->flags & 2)) {
        int *contour = reinterpret_cast<int *>(reinterpret_cast<const GXObFrame *>(frame)->hotspot_b);
        if (contour) {
            int index = event->a.flipX ? contour[2] - 1 : 0;
            unsigned int height = ((unsigned char *)contour)[12 + index];
            if (height)
                top = (height - 1) * 0x10000 + contour[1] + event->a.y;
        }
    }
    if (event->b.bottom < top) {
        other->set_rider(platform);
        other->gob_f114 = 4;
        return 1;
    }
    if (other->gob_rightEdge)
        platform_resolve_player_crush_contact(platform, other);
    other->gob_leftEdge = event->a.left;
    other->gob_xpos += static_cast<int32_t>(event->a.left) - static_cast<int32_t>(event->b.right);
    if (platform->gob_work7 & 0x1000)
        player_try_attach_to_platform_contact(platform, event, 1);
    gCollisionPlatformStateFlag = 1;
    gPlayerPlayerSideCrawlPointer = platform;
    return 1;
}

// The backup translation below erased field offsets and fixed-point constants.
// The frame's height bytes describe the surface under the player, including
// platforms whose Y position changes between frames.
[[maybe_unused]] static int HandleContourPlatform(GXObject *platform, CollisionEvent *event) {
    GXObject *other = platform->hit_object(); // gob_pgobClidWith at +0x178
    if (other != gPlayerObject || event->type || (platform->gob_work7 & 0x100))
        return 0;
    unsigned int *frame = reinterpret_cast<unsigned int *>(GOB_GetCurrentFrameWithDefault(platform));
    if (!frame || !(frame[0] & 2))
        return 0;
    // The original carries an existing rider by the platform's frame delta
    // before testing the current contour. This also covers the edge where the
    // next contour height is zero and the rider steps off.
    if (other->rider() == platform) {
        other->gob_xpos += platform->gob_xpos - platform->gob_xold;
        TILES_CheckXTileClid(gBlockAnims, other, 0);
        other->gob_ypos += platform->gob_ypos - platform->gob_yold;
        TILES_CheckYTileClid(gBlockAnims, other, 0);
    }
    int *contour = reinterpret_cast<int *>(reinterpret_cast<const GXObFrame *>(frame)->hotspot_b);
    if (!contour || contour[2] <= 0)
        return 0;
    int distance = (platform->gob_flags & 0x80000000U) ? platform->gob_xpos - other->gob_xpos - contour[0]
                                                       : other->gob_xpos - platform->gob_xpos - contour[0];
    int index = distance >> 16;
    if (index < 0 || index >= contour[2])
        return 0;
    unsigned int height = ((unsigned char *)contour)[12 + index];
    if (!height)
        return 1;
    int top = height * 0x10000 + contour[1] + platform->gob_ypos;
    int y = other->gob_ypos;
    if ((top <= y && other->gob_yold <= top + 0x20000 && other->gob_yVel >= 0) ||
        (y <= top && top - 0x80000 < y && other->gob_oldContourDist == 0))
        other->set_rider(platform);
    if (other->rider() == platform && other->gob_yVel >= 0) {
        platform->gob_flags2 |= 0x800;
        other->gob_f114 = 0;
        other->gob_topEdge = top;
        other->gob_ypos = top;
    }
    return 1;
}

extern "C" void collision_event_handler(void *platformAddress, CollisionEvent *incomingEvent) {
    GXObject *platform = static_cast<GXObject *>(platformAddress);
    int isPlayerObject;
    int platformDeltaY;
    unsigned int *platformFrame;
    int platformDeltaX;
    unsigned int platformHorizontalFlip;
    GXObject *contactObject;
    int *contourData;
    int overlapMagnitude;
    int *contactFrame;
    int contactBottom;
    unsigned int *oldPlatformFrame;
    char *surfaceRelationLabel;
    unsigned int collisionValue;
    int horizontalOverlap;
    unsigned int collisionFlags;
    unsigned int savedPlatformFlags;
    int platformContactX;
    int resolutionValue;
    [[maybe_unused]] unsigned int *unusedPlatformFrame;
    int contourValue;
    int contourIndex;
    unsigned int clampedContourIndex;
    int sideIndex;
    CollisionEvent eventCopy;
    unsigned int previousSurfaceY;
    struct {
        AngleEdges platformBounds;
        AngleEdges otherBounds;
    } frame;
    int platformTop;
    [[maybe_unused]] int unusedCollisionScratch18;
    [[maybe_unused]] unsigned int unusedCollisionScratch17;
    [[maybe_unused]] int unusedCollisionScratch16;
    [[maybe_unused]] int unusedCollisionScratch15;
    [[maybe_unused]] unsigned int unusedCollisionScratch14;
    [[maybe_unused]] unsigned int unusedCollisionScratch12;
    [[maybe_unused]] int unusedCollisionScratch11;
    [[maybe_unused]] int unusedCollisionScratch10;
    [[maybe_unused]] int unusedCollisionScratch9;
    [[maybe_unused]] int unusedCollisionScratch8;
    [[maybe_unused]] int unusedCollisionScratch7;
    [[maybe_unused]] unsigned int unusedCollisionScratch6;
    [[maybe_unused]] int unusedCollisionScratch5;
    [[maybe_unused]] int unusedCollisionScratch4;
    [[maybe_unused]] unsigned int unusedCollisionScratch3;
    [[maybe_unused]] unsigned int unusedCollisionScratch2;
    [[maybe_unused]] int unusedCollisionScratch1;
    [[maybe_unused]] int unusedCollisionScratch21;
    [[maybe_unused]] int unusedCollisionScratch20;
    [[maybe_unused]] int unusedCollisionScratch13;
    collisionValue = 0;
    resolutionValue = -1;
    if (incomingEvent->code != 0) {
        collisionValue = (*reinterpret_cast<unsigned int *>(platform->hit_box())) & 0xffff;
    }
    platformDeltaX = platform->gob_xpos - platform->gob_xold;
    platformDeltaY = platform->gob_ypos - platform->gob_yold;
    contactObject = platform->hit_object();
    platformHorizontalFlip = platform->gob_flags & 0x80000000U;
    isPlayerObject = gPlayerObject == contactObject;
    if ((collisionValue == 1) && (isPlayerObject)) {
        PlayerDamage();
    }
    if ((static_cast<uint32_t>(platform->gob_work7) & 0x100) != 0) {
        if (isPlayerObject) {
            if (gPlayerPlayerFaceSupportTransitionsPointerSlot2 != nullptr)
                gPlayerPlayerFaceSupportTransitionsPointer = platformAddress;
            else
                gPlayerPlayerFaceSupportTransitionsPointerSlot2 = platformAddress;
        }
    } else {
        if (incomingEvent->type != 0) {
            return;
        }
        platformFrame = reinterpret_cast<unsigned int *>(GOB_GetCurrentFrameWithDefault(platform));
        if (platformFrame == (unsigned int *)0) {
            return;
        }
        collisionValue = static_cast<uint32_t>(platform->gob_work7);
        if (((collisionValue & 0x80) != 0) ||
            ((((collisionValue & 0x8000) != 0 && (isPlayerObject)) && (gPlayerPlatformContactState != 0)))) {
            if ((platform_support_object != platformAddress) &&
                (((!isPlayerObject || ((collisionValue & 0x2000) == 0)) ||
                  ((reinterpret_cast<unsigned char *>(&gInputControllers)[0x00] != '\0' ||
                    (reinterpret_cast<unsigned char *>(&gInputControllers)[0x01] != '\0')))))) {
                eventCopy = *incomingEvent;
                frame.otherBounds.frame = reinterpret_cast<int *>(GOB_GetOldFrame(contactObject));
                frame.otherBounds.x = contactObject->gob_xold;
                frame.otherBounds.y = contactObject->gob_yold;
                frame.otherBounds.flipX = (unsigned int)contactObject->gob_oldFlags >> 31;
                frame.otherBounds.flipY = ((unsigned int)contactObject->gob_oldFlags & 0x40000000U) >> 30;
                frame.otherBounds.angle = (contactObject->gob_angle + 0x200000U) & 0xc00000U;
                CLD_ComputeAngleEdgesWithFrame(&frame.otherBounds);
                frame.platformBounds.frame = reinterpret_cast<int *>(GOB_GetOldFrame(platform));
                frame.platformBounds.x = platform->gob_xold;
                frame.platformBounds.y = platform->gob_yold;
                savedPlatformFlags = static_cast<uint32_t>(platform->gob_oldFlags);
                frame.platformBounds.flipX = (savedPlatformFlags & 0x80000000U) >> 31;
                frame.platformBounds.flipY = (savedPlatformFlags & 0x40000000U) >> 30;
                frame.platformBounds.angle = (platform->gob_angle + 0x200000U) & 0xc00000U;
                CLD_ComputeAngleEdgesWithFrame(&frame.platformBounds);
                resolutionValue = eventCopy.a.top;
                if (eventCopy.a.top <= eventCopy.b.top)
                    resolutionValue = eventCopy.b.top;
                contourValue = eventCopy.a.bottom;
                if (eventCopy.b.bottom <= eventCopy.a.bottom)
                    contourValue = eventCopy.b.bottom;
                resolutionValue -= contourValue;
                resolutionValue = (resolutionValue ^ (resolutionValue >> 31)) - (resolutionValue >> 31);
                overlapMagnitude = eventCopy.b.left;
                if (eventCopy.b.left <= eventCopy.a.left)
                    overlapMagnitude = eventCopy.a.left;
                horizontalOverlap = eventCopy.a.right;
                if (eventCopy.b.right <= eventCopy.a.right)
                    horizontalOverlap = eventCopy.b.right;
                overlapMagnitude -= horizontalOverlap;
                overlapMagnitude = (overlapMagnitude ^ (overlapMagnitude >> 31)) - (overlapMagnitude >> 31);
                collisionFlags = (0 - (unsigned int)(resolutionValue < overlapMagnitude)) & 0x10;
                collisionFlags |= (((frame.otherBounds.bottom - frame.platformBounds.top) > 0) - 1) & 4;
                collisionFlags |= (((frame.platformBounds.bottom - frame.otherBounds.top) > 0) - 1) & 8;
                collisionFlags |= (unsigned int)((frame.otherBounds.right - frame.platformBounds.left) <= 0);
                collisionFlags |= (((frame.platformBounds.right - frame.otherBounds.left) > 0) - 1) & 2;
                resolutionValue = ((int *)&gCollisionPlatformContactSide)[collisionFlags];
                switch (resolutionValue) {
                case 0:
                    resolutionValue = 0;
                    break;
                case 1:
                    platformTop = eventCopy.a.top;
                    if ((reinterpret_cast<const GXObFrame *>(eventCopy.a.frame)->flags & 2) != 0) {
                        const int *frameContour = reinterpret_cast<const int *>(
                            reinterpret_cast<const GXObFrame *>(eventCopy.a.frame)->hotspot_b);
                        contourValue = 0;
                        if (eventCopy.a.flipX != 0)
                            contourValue = frameContour[2] - 1;
                        collisionFlags = (unsigned int)((const unsigned char *)frameContour)[contourValue + 0xc];
                        if (collisionFlags != 0)
                            platformTop = (collisionFlags - 1) * 0x10000 + frameContour[1] + eventCopy.a.y;
                    }
                    if (((int)eventCopy.b.bottom) < platformTop) {
                        resolutionValue = 0;
                        contactObject->set_rider(platform);
                        contactObject->gob_f114 = 4;
                    } else if ((((int)eventCopy.b.top) < platformTop) ||
                               (((int)eventCopy.a.bottom) < ((int)eventCopy.b.bottom))) {
                        if (isPlayerObject) {
                            if ((platformTop <= ((int)eventCopy.b.bottom)) && (((int)eventCopy.b.top) < platformTop))
                                player_platform_collision_noop_hook();
                            if (contactObject->gob_rightEdge != 0)
                                platform_resolve_player_crush_contact(platform, contactObject);
                            gCollisionPlatformStateFlag = 1;
                            gPlayerPlayerSideCrawlPointer = platform;
                        }
                        contactObject->gob_leftEdge = ((int)eventCopy.a.left);
                        contactObject->gob_xpos += ((int)eventCopy.a.left) - ((int)eventCopy.b.right);
                    } else {
                        if (isPlayerObject && contactObject->gob_rightEdge != 0)
                            platform_resolve_player_crush_contact(platform, contactObject);
                        contactObject->gob_leftEdge = ((int)eventCopy.a.left);
                        contactObject->gob_xpos += ((int)eventCopy.a.left) - ((int)eventCopy.b.right);
                        if (isPlayerObject) {
                            if ((platform->gob_work7 & 0x1000) != 0)
                                player_try_attach_to_platform_contact(platform, &eventCopy, 1);
                            gCollisionPlatformStateFlag = 1;
                            gPlayerPlayerSideCrawlPointer = platform;
                            break;
                        }
                    }
                    break;
                case 2:
                    platformTop = eventCopy.a.top;
                    if ((reinterpret_cast<const GXObFrame *>(eventCopy.a.frame)->flags & 2) != 0) {
                        const int *frameContour = reinterpret_cast<const int *>(
                            reinterpret_cast<const GXObFrame *>(eventCopy.a.frame)->hotspot_b);
                        contourValue = 0;
                        if (eventCopy.a.flipX == 0)
                            contourValue = frameContour[2] - 1;
                        collisionFlags = (unsigned int)((const unsigned char *)frameContour)[contourValue + 0xc];
                        if (collisionFlags != 0)
                            platformTop = (collisionFlags - 1) * 0x10000 + frameContour[1] + eventCopy.a.y;
                    }
                    if (((int)eventCopy.b.bottom) < platformTop) {
                        resolutionValue = 0;
                    } else if ((((int)eventCopy.b.top) < platformTop) ||
                               (((int)eventCopy.a.bottom) < ((int)eventCopy.b.bottom))) {
                        if (isPlayerObject) {
                            if ((platformTop <= eventCopy.b.bottom) && (eventCopy.b.top < platformTop))
                                player_platform_collision_noop_hook();
                            if (contactObject->gob_leftEdge != 0)
                                platform_resolve_player_crush_contact(platform, contactObject);
                            gCollisionPlatformStateFlag = 2;
                            gPlayerPlayerSideCrawlPointer = platform;
                        }
                        contactObject->gob_xpos += ((int)eventCopy.a.right) - ((int)eventCopy.b.left);
                        contactObject->gob_rightEdge = ((int)eventCopy.a.right);
                    } else {
                        if (isPlayerObject && contactObject->gob_leftEdge != 0)
                            platform_resolve_player_crush_contact(platform, contactObject);
                        contactObject->gob_xpos += ((int)eventCopy.a.right) - ((int)eventCopy.b.left);
                        contactObject->gob_rightEdge = ((int)eventCopy.a.right);
                        if (isPlayerObject) {
                            if ((platform->gob_work7 & 0x1000) != 0)
                                player_try_attach_to_platform_contact(platform, &eventCopy, 0);
                            gCollisionPlatformStateFlag = 2;
                            gPlayerPlayerSideCrawlPointer = platform;
                            break;
                        }
                    }
                    break;
                case 3:
                    if (isPlayerObject) {
                        if ((platform->gob_work7 & 0x10000) != 0) {
                            platform_resolve_player_crush_contact(platform, contactObject);
                            break;
                        }
                    } else if ((platform->gob_work7 & 0x10000) != 0) {
                        platform_separate_object_horizontally(reinterpret_cast<GXObject *>(platform),
                                                              reinterpret_cast<GXObject *>(contactObject));
                    }
                    contactObject->gob_ypos += ((int)eventCopy.a.bottom) - ((int)eventCopy.b.top);
                    contactObject->gob_bottomEdge = ((int)eventCopy.a.bottom);
                    if (isPlayerObject) {
                        contactObject->gob_yVel = 0;
                        if ((platform->gob_work7 & 0x1000) != 0)
                            player_try_attach_to_platform_contact(platform, &eventCopy, 2);
                        gCollisionPlatformStateFlag = 3;
                        gPlayerPlayerSideCrawlPointer = platform;
                    }
                    break;
                default:
                    resolutionValue = 0;
                }
            }
        } else {
            resolutionValue = 0;
        }
    }
    if (resolutionValue != 0) {
        return;
    }
    if (contactObject->rider() == platform) {
        contactObject->gob_xpos += platformDeltaX;
        TILES_CheckXTileClid(gBlockAnims, contactObject, nullptr);
        contactObject->gob_ypos += platformDeltaY;
        TILES_CheckYTileClid(gBlockAnims, contactObject, nullptr);
    }
    if ((reinterpret_cast<GXObFrame *>(platformFrame)->flags & 2) != 0) {
        contourData = reinterpret_cast<int *>(reinterpret_cast<GXObFrame *>(platformFrame)->hotspot_b);
        if (platformHorizontalFlip == 0)
            resolutionValue = (contactObject->gob_xpos - platform->gob_xpos) - *contourData;
        else
            resolutionValue = (platform->gob_xpos - contactObject->gob_xpos) - *contourData;
        contourIndex = resolutionValue >> 16;
        if ((contourIndex >= 0) && ((unsigned int)contourIndex < (unsigned int)contourData[2])) {
            collisionValue =
                (unsigned int)gex::byte_offset_ref<unsigned char>((char *)contourData + contourIndex + 0xc);
            if (collisionValue == 0) {
                TracePrintf_Debug(reinterpret_cast<const char *>(kStrCollisionPlatformBadContourInObjectTypeLd),
                                  platform->gob_type, contourIndex);
                return;
            }
            resolutionValue = contactObject->gob_ypos;
            collisionValue = contourData[1] + collisionValue * 0x10000 + platform->gob_ypos;
            if ((((int)collisionValue <= resolutionValue) && (resolutionValue < (int)(collisionValue + 0x80000))) ||
                ((resolutionValue <= (int)collisionValue) && ((int)(collisionValue - 0x80000) < resolutionValue) &&
                 contactObject->gob_oldContourDist == 0))
                contactObject->set_rider(platform);
        } else {
            if ((platform->gob_work7 & 0x80) == 0)
                return;
            contactFrame = reinterpret_cast<int *>(GOB_GetCurrentFrameWithDefault(contactObject));
            collisionFlags = platform->gob_flags & 0x80000000U;
            if (collisionFlags != 0) {
                if (contourIndex >= 0) {
                    if ((contactObject->gob_flags & 0x80000000U) != 0)
                        resolutionValue = -*contactFrame;
                    else
                        resolutionValue = contactFrame[2];
                } else {
                    if ((contactObject->gob_flags & 0x80000000U) != 0)
                        resolutionValue = -contactFrame[2];
                    else
                        resolutionValue = *contactFrame;
                }
            } else {
                if (contourIndex >= 0) {
                    if ((contactObject->gob_flags & 0x80000000U) != 0)
                        resolutionValue = -contactFrame[2];
                    else
                        resolutionValue = *contactFrame;
                } else {
                    if ((contactObject->gob_flags & 0x80000000U) != 0)
                        resolutionValue = -*contactFrame;
                    else
                        resolutionValue = contactFrame[2];
                }
            }
            int oldX = contactObject->gob_xpos;
            resolutionValue = resolutionValue + oldX;
            if ((contactObject->gob_flags & 0x40000000U) != 0)
                contactBottom = -contactFrame[1];
            else
                contactBottom = contactFrame[3];
            contactBottom = contactBottom + contactObject->gob_ypos - 0x30000;
            if (contourIndex >= 0) {
                savedPlatformFlags = platformFrame[2];
                if (collisionFlags != 0)
                    savedPlatformFlags = -savedPlatformFlags;
            } else {
                savedPlatformFlags = *platformFrame;
                if (collisionFlags != 0)
                    savedPlatformFlags = -savedPlatformFlags;
            }
            platformContactX = savedPlatformFlags + platform->gob_xpos;
            if (platformHorizontalFlip == 0)
                sideIndex = (resolutionValue - *contourData) - platform->gob_xpos;
            else
                sideIndex = (platform->gob_xpos - *contourData) - resolutionValue;
            unsigned int sideHeight =
                (unsigned int)gex::byte_offset_ref<unsigned char>((sideIndex >> 16) + 0xc + (char *)contourData);
            if (sideHeight == 0)
                return;
            if (contactBottom <= (int)((sideHeight - 1) * 0x10000 + contourData[1] + platform->gob_ypos))
                return;
            if (contourIndex < 0) {
                if (collisionFlags != 0) {
                    contactObject->gob_xpos = (platformContactX - resolutionValue) + oldX + 0x10000;
                    return;
                }
                contactObject->gob_xpos = (platformContactX - resolutionValue) + oldX - 0x10000;
                return;
            }
            if (collisionFlags != 0) {
                contactObject->gob_xpos = (platformContactX - resolutionValue) + oldX - 0x10000;
                return;
            }
            contactObject->gob_xpos = (platformContactX - resolutionValue) + oldX + 0x10000;
            return;
        }
    } else {
        collisionValue = incomingEvent->a.top;
    }
    oldPlatformFrame = reinterpret_cast<unsigned int *>(GOB_GetOldFrame(platform));
    if (oldPlatformFrame == (unsigned int *)0) {
        previousSurfaceY = collisionValue - 0x100000;
    } else if ((reinterpret_cast<GXObFrame *>(oldPlatformFrame)->flags & 2) != 0) {
        contourData = reinterpret_cast<int *>(reinterpret_cast<GXObFrame *>(oldPlatformFrame)->hotspot_b);
        if ((static_cast<uint32_t>(platform->gob_oldFlags) & 0x80000000U) == 0) {
            resolutionValue = contactObject->gob_xold - platform->gob_xold;
        } else {
            resolutionValue = platform->gob_xold - contactObject->gob_xold;
        }
        clampedContourIndex = (resolutionValue - *contourData) >> 16;
        if ((int)clampedContourIndex < 0)
            clampedContourIndex = 0;
        else if ((unsigned int)contourData[2] <= clampedContourIndex)
            clampedContourIndex = contourData[2] - 1;
        clampedContourIndex =
            (unsigned int)gex::byte_offset_ref<unsigned char>((char *)contourData + clampedContourIndex + 0xc);
        if (clampedContourIndex != 0)
            previousSurfaceY = (clampedContourIndex - 1) * 0x10000 + contourData[1] + platform->gob_yold;
        else
            previousSurfaceY = collisionValue - 0x180000;
    } else {
        previousSurfaceY = incomingEvent->a.top;
    }
    if (gDebugVar > 2) {
        surfaceRelationLabel = gCollisionPlatformAboveSurfaceText;
        if (contactObject->rider() != platform)
            surfaceRelationLabel = gCollisionPlatformBelowSurfaceText;
        crt_print_formatted_stdout((const char *)&kStrLevelRuntime, surfaceRelationLabel);
        crt_print_formatted_stdout(gCollisionPlatformDebugAssertionText, contactObject->gob_ypos >> 16);
        crt_print_formatted_stdout(gCollisionPlatformContactXText, (int)collisionValue >> 16);
        crt_print_formatted_stdout(gCollisionPlatformContactYText, (int)collisionValue >> 16);
        crt_print_formatted_stdout(gCollisionPlatformCollisionFailureText, contactObject->gob_yVel >> 16);
    }
    if (((contactObject->rider() == platform && contactObject->gob_yVel >= 0) ||
         ((int)collisionValue <= contactObject->gob_ypos &&
          contactObject->gob_yold <= (int)(previousSurfaceY + 0x20000) && contactObject->gob_yVel >= 0)) &&
        (isPlayerObject || (((unsigned int)contactObject->gob_flags >> 8) & 0xf) != 2)) {
        contactObject->set_rider(platform);
        platform->gob_flags2 |= 0x800;
        contactObject->gob_f114 = 0;
        contactObject->gob_topEdge = collisionValue;
        contactObject->gob_ypos = collisionValue;
    }
}

// --- platform_do_it ---
extern "C" {
void platform_mode_zero_update_stub();
void GOB_SetupMovement(char *);
void object_movement_setup_noop_hook();

void PlatformDoIt(GXObject *platform) {
    using Callback = void (*)(void **);
    static const Callback setup[] = {
        [](void **) { platform_mode_zero_update_stub(); },
        [](void **object) { GOB_SetupMovement(reinterpret_cast<char *>(object)); },
        [](void **object) { object_setup_movement_mode_two(reinterpret_cast<char *>(object)); },
        nullptr,
    };
    static const Callback update[] = {
        [](void **object) { object_advance_motion_path(reinterpret_cast<GXObject *>(object)); },
        object_step_physics_xy,
        [](void **) { object_movement_setup_noop_hook(); },
        nullptr,
    };
    platform->gob_xold = platform->gob_xpos;
    platform->gob_yold = platform->gob_ypos;
    platform->gob_oldFlags = platform->gob_flags;
    platform->gob_oldGroup = platform->gob_currentFrameGroup;
    platform->gob_oldIndex = platform->gob_currentFrameIndex;
    platform->gob_leftEdge = 0;
    platform->gob_rightEdge = 0;
    platform->gob_topEdge = 0;
    platform->gob_bottomEdge = 0;
    platform->gob_flags2 = (((platform->gob_flags2 * 2 ^ platform->gob_flags2) & 0x200) ^ platform->gob_flags2);
    platform->gob_flags2 = platform->gob_flags2 & 0xfffffeff;
    int contourSurfaceHeight = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(platform));
    if (contourSurfaceHeight == 0) {
        if (platform->gob_newState >= 0) {
            setup[platform->gob_newState](reinterpret_cast<void **>(platform));
            platform->gob_newState = -1;
        } else {
            update[platform->gob_state](reinterpret_cast<void **>(platform));
        }
        int32_t animationPhase = platform->gob_yVel + platform->gob_work0;
        platform->gob_yVel = animationPhase;
        if (animationPhase > 0x10000) {
            platform->gob_yVel = animationPhase - 0x10000;
            platform->gob_currentFrameIndex += 1;
        }
    }
    if (platform->gob_f114 == -1)
        platform->gob_f110 = 0;
    platform->gob_f114 = -1;
}
}

// --- platform_draw ---
extern "C" {

#define T3(i) gex::quarter_sine(-128, i)
#define T5(i) gex::quarter_sine(0, i)
#define T7(i) gex::quarter_sine(128, i)
#define T9(i) gex::quarter_sine(256, i)
extern int gEncounterScriptMotionOffset;
extern unsigned char gCollisionPlatformTable[];
void PlatformDraw(GXObject *gob) {
    int sx;
    int sy;

    gEncounterScriptMotionOffset += 0x10000;
    if (gEncounterScriptMotionOffset >= 0x1000000)
        gEncounterScriptMotionOffset -= 0x1000000;
    sx = ((gEncounterScriptMotionOffset >> 16) < 0
              ? -((-(gEncounterScriptMotionOffset >> 16)) > 256
                      ? (((-(gEncounterScriptMotionOffset >> 16)) % 256) > 128
                             ? -((((-(gEncounterScriptMotionOffset >> 16)) % 256) - 128) > 64
                                     ? T9(-((-(gEncounterScriptMotionOffset >> 16)) % 256))
                                     : T3((-(gEncounterScriptMotionOffset >> 16)) % 256))
                             : ((((-(gEncounterScriptMotionOffset >> 16)) % 256)) > 64
                                    ? T7(-((-(gEncounterScriptMotionOffset >> 16)) % 256))
                                    : T5((-(gEncounterScriptMotionOffset >> 16)) % 256)))
                      : ((-(gEncounterScriptMotionOffset >> 16)) > 128
                             ? -(((-(gEncounterScriptMotionOffset >> 16)) - 128) > 64
                                     ? T9(-(-(gEncounterScriptMotionOffset >> 16)))
                                     : T3(-(gEncounterScriptMotionOffset >> 16)))
                             : ((-(gEncounterScriptMotionOffset >> 16)) > 64
                                    ? T7(-(-(gEncounterScriptMotionOffset >> 16)))
                                    : T5(-(gEncounterScriptMotionOffset >> 16)))))
              : ((gEncounterScriptMotionOffset >> 16) > 256
                     ? (((gEncounterScriptMotionOffset >> 16) % 256) > 128
                            ? -((((gEncounterScriptMotionOffset >> 16) % 256) - 128) > 64
                                    ? T9(-((gEncounterScriptMotionOffset >> 16) % 256))
                                    : T3((gEncounterScriptMotionOffset >> 16) % 256))
                            : ((((gEncounterScriptMotionOffset >> 16) % 256)) > 64
                                   ? T7(-((gEncounterScriptMotionOffset >> 16) % 256))
                                   : T5((gEncounterScriptMotionOffset >> 16) % 256)))
                     : ((gEncounterScriptMotionOffset >> 16) > 128
                            ? -(((gEncounterScriptMotionOffset >> 16) - 128) > 64
                                    ? T9(-(gEncounterScriptMotionOffset >> 16))
                                    : T3(gEncounterScriptMotionOffset >> 16))
                            : ((gEncounterScriptMotionOffset >> 16) > 64 ? T7(-(gEncounterScriptMotionOffset >> 16))
                                                                         : T5(gEncounterScriptMotionOffset >> 16))))) *
         5;
    if (sx < 0)
        sx = -sx;
    sy = (((gEncounterScriptMotionOffset >> 16) + 64) < 0
              ? -((-((gEncounterScriptMotionOffset >> 16) + 64)) > 256
                      ? (((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256) > 128
                             ? -((((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256) - 128) > 64
                                     ? T9(-((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256))
                                     : T3((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256))
                             : ((((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256)) > 64
                                    ? T7(-((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256))
                                    : T5((-((gEncounterScriptMotionOffset >> 16) + 64)) % 256)))
                      : ((-((gEncounterScriptMotionOffset >> 16) + 64)) > 128
                             ? -(((-((gEncounterScriptMotionOffset >> 16) + 64)) - 128) > 64
                                     ? T9(-(-((gEncounterScriptMotionOffset >> 16) + 64)))
                                     : T3(-((gEncounterScriptMotionOffset >> 16) + 64)))
                             : ((-((gEncounterScriptMotionOffset >> 16) + 64)) > 64
                                    ? T7(-(-((gEncounterScriptMotionOffset >> 16) + 64)))
                                    : T5(-((gEncounterScriptMotionOffset >> 16) + 64)))))
              : (((gEncounterScriptMotionOffset >> 16) + 64) > 256
                     ? ((((gEncounterScriptMotionOffset >> 16) + 64) % 256) > 128
                            ? -(((((gEncounterScriptMotionOffset >> 16) + 64) % 256) - 128) > 64
                                    ? T9(-(((gEncounterScriptMotionOffset >> 16) + 64) % 256))
                                    : T3(((gEncounterScriptMotionOffset >> 16) + 64) % 256))
                            : (((((gEncounterScriptMotionOffset >> 16) + 64) % 256)) > 64
                                   ? T7(-(((gEncounterScriptMotionOffset >> 16) + 64) % 256))
                                   : T5(((gEncounterScriptMotionOffset >> 16) + 64) % 256)))
                     : (((gEncounterScriptMotionOffset >> 16) + 64) > 128
                            ? -((((gEncounterScriptMotionOffset >> 16) + 64) - 128) > 64
                                    ? T9(-((gEncounterScriptMotionOffset >> 16) + 64))
                                    : T3((gEncounterScriptMotionOffset >> 16) + 64))
                            : (((gEncounterScriptMotionOffset >> 16) + 64) > 64
                                   ? T7(-((gEncounterScriptMotionOffset >> 16) + 64))
                                   : T5((gEncounterScriptMotionOffset >> 16) + 64))))) *
         5;
    if (sy < 0)
        sy = -sy;
    if (gCollisionPlatformTable[0]) {
        gob->gob_angle = gEncounterScriptMotionOffset;
        gob->gob_xScale = sx;
        gob->gob_yScale = sy;
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
        return;
    }
    gob->gob_xScale = 0x10000;
    gob->gob_yScale = 0x10000;
    gob->gob_angle = 0;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
}
}

// --- platform_mode_zero_update_stub ---
extern "C" {
extern "C" void platform_mode_zero_update_stub() {}
}
