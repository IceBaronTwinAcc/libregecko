#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/game/level_api.h"

extern "C" int gObjectBubbleRiseRate;
extern "C" int gObjectBubbleTargetHeight;
extern "C" int gObjectBubbleDriftSpeed;
extern "C" int gObjectBubbleWobbleAmplitude;
extern "C" int gObjectBubbleDriftRandomRange;
extern "C" int gObjectBubbleMinimumDrift;

extern "C" void bubble_update_rise_and_drift(GXObject *bubble) {
    int bubbleVelocityOrY;
    int bubbleX;
    if (OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(bubble)) != 0)
        return;

    bubbleVelocityOrY = bubble->gob_yVel;
    if (bubbleVelocityOrY < gObjectBubbleTargetHeight) {
        bubbleVelocityOrY += gObjectBubbleRiseRate;
    } else if (bubbleVelocityOrY > gObjectBubbleTargetHeight) {
        bubbleVelocityOrY -= gObjectBubbleRiseRate;
    }
    bubble->gob_yVel = bubbleVelocityOrY;

    if (bubble->gob_work0 == 0) {
        bubbleVelocityOrY = bubble->gob_xVel;
        bubbleX = gObjectBubbleWobbleAmplitude;
        if (bubbleVelocityOrY < 0) {
            bubbleX = -bubbleX;
            if (bubbleX <= bubbleVelocityOrY) {
                bubble->gob_work0 = 1;
            } else {
                bubbleVelocityOrY = gObjectBubbleDriftSpeed + bubbleVelocityOrY;
                bubble->gob_xVel = bubbleVelocityOrY;
            }
        } else if (bubbleX < bubbleVelocityOrY) {
            bubbleVelocityOrY -= gObjectBubbleDriftSpeed;
            bubble->gob_xVel = bubbleVelocityOrY;
        } else {
            bubble->gob_work0 = 1;
        }
    } else if (bubble->gob_work1 > 0) {
        bubble->gob_work1--;
    } else {
        bubbleVelocityOrY = UTL_ReallyRandom(gObjectBubbleDriftRandomRange);
        bubble->gob_work1 = gObjectBubbleMinimumDrift + bubbleVelocityOrY;
        bubbleVelocityOrY = UTL_ReallyRandom(9);
        bubble->gob_xVel = (bubbleVelocityOrY - 4) * 0x10000 >> 2;
    }

    bubbleX = bubble->gob_xVel + bubble->gob_xpos;
    bubble->gob_xpos = bubbleX;
    bubbleVelocityOrY = bubble->gob_yVel + bubble->gob_ypos;
    bubble->gob_ypos = bubbleVelocityOrY;
    if ((GetTileFlagsAtPosition(bubbleX, bubbleVelocityOrY) & 1) != 0)
        GOB_DisplayObject(reinterpret_cast<GXObject *>(bubble));
    else
        GOB_RemoveObject(bubble);
}