#include "gex/game/globals.h"
#include "gex/game/level_state.h"
#include "gex/game/object.h"
#include "gex/engine/level_api.h"
#include "gex/game/level_api.h"
#include "gex/game/player_api.h"

extern "C" {
int abs(int);

extern int gLevelCameraHorizontalSpeedHistoryIndex;
extern int gLevelCameraVerticalDeltaHistoryIndex;
extern int gLevelCameraHorizontalDeltaHistoryIndex;
extern int gLevelCameraHorizontalSpeedHistory[32];
extern int gLevelCameraHorizontalSpeedAccumulator;
extern int gLevelCameraVerticalDeltaAccumulator;
extern int gLevelCameraVerticalSpeedAccumulator;
extern int gLevelCameraHorizontalFollowTarget;
extern int gLevelCameraHorizontalDeltaAccumulator;
extern int gLevelCameraVerticalFollowTarget;
extern int gLevelCameraHorizontalDeltaHistory[8];
extern int gLevelCameraVerticalDeltaHistory[2];
extern int gLevelCameraVerticalSpeedHistoryIndex;
extern int gLevelCameraVerticalSpeedHistory[32];

extern int camera_get_player_facing_index(void);

void CAMERA_UpdateFollow(void) {
    int speedY, speedX, screenY, screenX;
    int playerX, playerY;
    int playerDeltaX, playerDeltaY;
    int movingLeft, movingRight, movingUp, movingDown;
    int leftFlag = 1, rightFlag = 1;
    int targetX, targetY;
    int absoluteScreenY;

    if (gPlayerObject == 0 || gCameraLevelIntroEnabled == 0) {
        return;
    }

    gCameraBarrierPreviousDeltaX = gCameraXPosition;
    gCameraBarrierPreviousDeltaY = gCameraYPosition;
    speedY = gLevelCameraVerticalFollowSpeed;

    playerX = gPlayerObject->gob_xpos;
    screenX = playerX - gCameraXPosition + gCameraScreenOffsetX;
    playerY = gPlayerObject->gob_ypos;
    screenY = playerY - gCameraYPosition + gCameraScreenOffsetY;

    if (gPlayerCurrentTransitionState == 10) {
        playerDeltaX = 0;
    } else {
        playerDeltaX = playerX - gLevelM1EnterLevelPointer;
    }

    movingLeft = (playerDeltaX < 0);
    movingRight = (playerDeltaX > 0);
    if (playerDeltaX < 0) {
        speedX = gLevelCameraHorizontalFollowSpeed - playerDeltaX;
    } else {
        speedX = gLevelCameraHorizontalFollowSpeed + playerDeltaX;
    }

    playerDeltaY = playerY - gLevelCameraSomeKindOfLogicPointer;
    movingUp = (playerDeltaY < 0);
    movingDown = (playerDeltaY > 0);
    gLevelM1EnterLevelPointer = playerX;
    gLevelCameraSomeKindOfLogicPointer = gPlayerObject->gob_ypos;

    if (gPlayerMotionCategory == 0 || gPlayerMotionCategory == 1) {
        // In retail GEX.exe (VC4), leftFlag/rightFlag were uninitialized and shared
        // stack slot 0x18(%esp) with playerX, so both stayed truthy unless set below.
        leftFlag = playerX;
        rightFlag = playerX;
        if (gPlayerCurrentTransitionState != 8) {
            int st = camera_get_player_facing_index();
            if (st == 6) {
                rightFlag = 0;
                leftFlag = 1;
            }
            if (st == 10) {
                rightFlag = 1;
                leftFlag = 0;
            }
        }
        if (movingLeft) {
            gLevelCameraHorizontalDeltaAccumulator -=
                gLevelCameraHorizontalDeltaHistory[gLevelCameraHorizontalDeltaHistoryIndex];
            gLevelCameraHorizontalDeltaHistory[gLevelCameraHorizontalDeltaHistoryIndex] = playerDeltaX;
            gLevelCameraHorizontalDeltaAccumulator += playerDeltaX;
            gLevelCameraHorizontalDeltaHistoryIndex = (gLevelCameraHorizontalDeltaHistoryIndex + 1) & 7;
            if (leftFlag) {
                if (gLevelCameraHorizontalDeltaAccumulator < -0xd0000) {
                    gCameraPlayerDeadZoneLeft = gCameraPreviousLeftwardDeadZoneLeft;
                    gCameraPlayerDeadZoneRight = gCameraPreviousLeftwardDeadZoneRight;
                }
            } else {
                if (gLevelCameraHorizontalDeltaAccumulator < -0xd0000) {
                    gCameraPlayerDeadZoneLeft = 0xa00000;
                    gCameraPlayerDeadZoneRight = 0xa80000;
                }
            }
            gCameraPreviousLeftwardDeadZoneLeft = gCameraLeftwardTrackingLeftBoundary;
            gCameraPreviousLeftwardDeadZoneRight = gCameraLeftwardTrackingRightBoundary;
        } else if (movingRight) {
            gLevelCameraHorizontalDeltaAccumulator -=
                gLevelCameraHorizontalDeltaHistory[gLevelCameraHorizontalDeltaHistoryIndex];
            gLevelCameraHorizontalDeltaHistory[gLevelCameraHorizontalDeltaHistoryIndex] = playerDeltaX;
            gLevelCameraHorizontalDeltaAccumulator += playerDeltaX;
            gLevelCameraHorizontalDeltaHistoryIndex = (gLevelCameraHorizontalDeltaHistoryIndex + 1) & 7;
            if (rightFlag) {
                if (gLevelCameraHorizontalDeltaAccumulator > 0xd0000) {
                    gCameraPlayerDeadZoneLeft = gCameraPreviousRightwardDeadZoneLeft;
                    gCameraPlayerDeadZoneRight = gCameraPreviousRightwardDeadZoneRight;
                }
            } else {
                if (gLevelCameraHorizontalDeltaAccumulator > 0xd0000) {
                    gCameraPlayerDeadZoneLeft = 0x980000;
                    gCameraPlayerDeadZoneRight = 0xa00000;
                }
            }
            gCameraPreviousRightwardDeadZoneLeft = gCameraRightwardTrackingLeftBoundary;
            gCameraPreviousRightwardDeadZoneRight = gCameraRightwardTrackingRightBoundary;
        }
    } else if (gPlayerCurrentTransitionState == 7) {
        if (movingLeft && gCameraPlayerDeadZoneLeft > screenX) {
            gCameraPlayerDeadZoneLeft = gCameraPreviousRightwardDeadZoneLeft;
            gCameraPlayerDeadZoneRight = gCameraPreviousRightwardDeadZoneRight;
            gCameraPreviousRightwardDeadZoneLeft = gCameraRightwardTrackingLeftBoundary;
            gCameraPreviousRightwardDeadZoneRight = gCameraRightwardTrackingRightBoundary;
        } else if (movingRight && gCameraPlayerDeadZoneRight < screenX) {
            gCameraPlayerDeadZoneLeft = gCameraPreviousLeftwardDeadZoneLeft;
            gCameraPlayerDeadZoneRight = gCameraPreviousLeftwardDeadZoneRight;
            gCameraPreviousLeftwardDeadZoneLeft = gCameraLeftwardTrackingLeftBoundary;
            gCameraPreviousLeftwardDeadZoneRight = gCameraLeftwardTrackingRightBoundary;
        }
    } else {
        if (movingLeft && gCameraPlayerDeadZoneLeft > screenX) {
            gCameraPlayerDeadZoneLeft = gCameraPreviousLeftwardDeadZoneLeft;
            gCameraPlayerDeadZoneRight = gCameraPreviousLeftwardDeadZoneRight;
            gCameraPreviousLeftwardDeadZoneLeft = gCameraLeftwardTrackingLeftBoundary;
            gCameraPreviousLeftwardDeadZoneRight = gCameraLeftwardTrackingRightBoundary;
        } else if (movingRight && gCameraPlayerDeadZoneRight < screenX) {
            gCameraPlayerDeadZoneLeft = gCameraPreviousRightwardDeadZoneLeft;
            gCameraPlayerDeadZoneRight = gCameraPreviousRightwardDeadZoneRight;
            gCameraPreviousRightwardDeadZoneLeft = gCameraRightwardTrackingLeftBoundary;
            gCameraPreviousRightwardDeadZoneRight = gCameraRightwardTrackingRightBoundary;
        }
    }

    if (gPlayerMotionCategory != 4) {
        if (gCameraPlayerDeadZoneLeft > screenX) {
            speedX += 0x40000;
            gLevelCameraHorizontalFollowTarget = gCameraPlayerDeadZoneLeft;
        } else if (gCameraPlayerDeadZoneRight < screenX) {
            speedX += 0x40000;
            gLevelCameraHorizontalFollowTarget = gCameraPlayerDeadZoneRight;
        } else {
            gLevelCameraHorizontalFollowTarget = screenX;
        }
        gLevelCameraHorizontalSpeedAccumulator -=
            gLevelCameraHorizontalSpeedHistory[gLevelCameraHorizontalSpeedHistoryIndex];
        gLevelCameraHorizontalSpeedHistory[gLevelCameraHorizontalSpeedHistoryIndex] = speedX;
        gLevelCameraHorizontalSpeedAccumulator += speedX;
        gLevelCameraHorizontalSpeedHistoryIndex = (gLevelCameraHorizontalSpeedHistoryIndex + 1) & 0x1f;
        speedX = gLevelCameraHorizontalSpeedAccumulator >> 5;
    } else {
        if (movingLeft && screenX < 0xa00000) {
            gCameraPlayerDeadZoneLeft = gCameraPreviousLeftwardDeadZoneLeft;
            gCameraPlayerDeadZoneRight = gCameraPreviousLeftwardDeadZoneRight;
            gCameraPreviousLeftwardDeadZoneLeft = gCameraLeftwardTrackingLeftBoundary;
            gCameraPreviousLeftwardDeadZoneRight = gCameraLeftwardTrackingRightBoundary;
            speedX += 0x40000;
            gLevelCameraHorizontalFollowTarget = 0xa00000;
        } else if (movingRight && screenX > 0xa00000) {
            gCameraPlayerDeadZoneLeft = gCameraPreviousRightwardDeadZoneLeft;
            gCameraPlayerDeadZoneRight = gCameraPreviousRightwardDeadZoneRight;
            gCameraPreviousRightwardDeadZoneLeft = gCameraRightwardTrackingLeftBoundary;
            gCameraPreviousRightwardDeadZoneRight = gCameraRightwardTrackingRightBoundary;
            speedX += 0x40000;
            gLevelCameraHorizontalFollowTarget = 0xa00000;
        } else {
            speedX = 0;
            gLevelCameraHorizontalFollowTarget = screenX;
        }
    }

    if (gPlayerPreviousCollisionResponse != 0 && (gPlayerMotionCategory == 0 || gPlayerMotionCategory == 1)) {
        gLevelCameraVerticalDeltaAccumulator -= gLevelCameraVerticalDeltaHistory[gLevelCameraVerticalDeltaHistoryIndex];
        gLevelCameraVerticalDeltaHistory[gLevelCameraVerticalDeltaHistoryIndex] = playerDeltaY;
        gLevelCameraVerticalDeltaAccumulator += playerDeltaY;
        gLevelCameraVerticalDeltaHistoryIndex = (gLevelCameraVerticalDeltaHistoryIndex + 1) & 1;
        if (movingUp && gCameraPlayerDeadZoneTop > screenY) {
            gCameraPlayerDeadZoneBottom = gLevelCameraPreviousLowerDeadZone;
            gLevelCameraPreviousUpperDeadZone = gCameraPlayerDeadZoneInitialTop;
            gLevelCameraPreviousLowerDeadZone = gCameraPlayerDeadZoneInitialBottom;
            gCameraPlayerDeadZoneTop = 0x640000;
        } else if (movingDown && gCameraPlayerDeadZoneBottom < screenY) {
            gCameraPlayerDeadZoneBottom = gLevelCameraAlternateLowerDeadZone;
            gLevelCameraAlternateUpperDeadZone = gCameraPlayerDeadZoneInitialTop;
            gLevelCameraAlternateLowerDeadZone = gCameraPlayerDeadZoneInitialBottom;
            gCameraPlayerDeadZoneTop = 0x640000;
        }
        if (gLevelCameraVerticalDeltaAccumulator > 0x30000) {
            gCameraVerticalFollowTransitionState = 2;
            speedY += abs(playerDeltaY);
            gLevelCameraVerticalFollowTarget = gCameraPlayerDeadZoneTop;
            gLevelCameraVerticalSpeedAccumulator -=
                gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex];
            gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex] = speedY;
            gLevelCameraVerticalSpeedAccumulator += speedY;
            gLevelCameraVerticalSpeedHistoryIndex = (gLevelCameraVerticalSpeedHistoryIndex + 1) & 0x1f;
            speedY = gLevelCameraVerticalSpeedAccumulator >> 5;
        } else if (gLevelCameraVerticalDeltaAccumulator < -0x30000) {
            gCameraVerticalFollowTransitionState = 2;
            speedY += abs(playerDeltaY);
            gLevelCameraVerticalFollowTarget = gCameraPlayerDeadZoneBottom;
            gLevelCameraVerticalSpeedAccumulator -=
                gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex];
            gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex] = speedY;
            gLevelCameraVerticalSpeedAccumulator += speedY;
            gLevelCameraVerticalSpeedHistoryIndex = (gLevelCameraVerticalSpeedHistoryIndex + 1) & 0x1f;
            speedY = gLevelCameraVerticalSpeedAccumulator >> 5;
        } else {
            if (movingUp && gCameraPlayerDeadZoneTop > screenY) {
                gLevelCameraVerticalFollowTarget = gCameraPlayerDeadZoneTop;
            } else if (movingDown && gCameraPlayerDeadZoneBottom < screenY) {
                gLevelCameraVerticalFollowTarget = gCameraPlayerDeadZoneBottom;
            } else {
                gLevelCameraVerticalFollowTarget = screenY;
            }
            speedY += abs(playerDeltaY);
            gLevelCameraVerticalSpeedAccumulator -=
                gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex];
            gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex] = speedY;
            gLevelCameraVerticalSpeedAccumulator += speedY;
            gLevelCameraVerticalSpeedHistoryIndex = (gLevelCameraVerticalSpeedHistoryIndex + 1) & 0x1f;
            speedY = gLevelCameraVerticalSpeedAccumulator >> 5;
        }
    } else {
        gLevelCameraVerticalDeltaAccumulator -= gLevelCameraVerticalDeltaHistory[gLevelCameraVerticalDeltaHistoryIndex];
        gLevelCameraVerticalDeltaHistory[gLevelCameraVerticalDeltaHistoryIndex] = 0;
        gLevelCameraVerticalDeltaHistoryIndex = (gLevelCameraVerticalDeltaHistoryIndex + 1) & 1;
        if (gPlayerCurrentTransitionState == 9) {
            gLevelCameraVerticalFollowTarget = 0x960000;
            speedY += abs(playerDeltaY);
        } else if (gCameraPlayerDeadZoneTop > screenY) {
            gCameraPlayerDeadZoneTop = gLevelCameraPreviousUpperDeadZone;
            gCameraPlayerDeadZoneBottom = gLevelCameraPreviousLowerDeadZone;
            gLevelCameraPreviousUpperDeadZone = gCameraPlayerDeadZoneInitialTop;
            gLevelCameraPreviousLowerDeadZone = gCameraPlayerDeadZoneInitialBottom;
            speedY += abs(playerDeltaY);
            gLevelCameraVerticalFollowTarget = gCameraPlayerDeadZoneTop;
            gLevelCameraVerticalSpeedAccumulator -=
                gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex];
            gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex] = speedY;
            gLevelCameraVerticalSpeedAccumulator += speedY;
            gLevelCameraVerticalSpeedHistoryIndex = (gLevelCameraVerticalSpeedHistoryIndex + 1) & 0x1f;
            speedY = gLevelCameraVerticalSpeedAccumulator >> 5;
        } else if (gCameraPlayerDeadZoneBottom < screenY) {
            gCameraPlayerDeadZoneTop = gLevelCameraAlternateUpperDeadZone;
            gCameraPlayerDeadZoneBottom = gLevelCameraAlternateLowerDeadZone;
            gLevelCameraAlternateUpperDeadZone = gCameraPlayerDeadZoneInitialTop;
            gLevelCameraAlternateLowerDeadZone = gCameraPlayerDeadZoneInitialBottom;
            gLevelCameraVerticalFollowTarget = gCameraPlayerDeadZoneBottom;
            speedY += abs(playerDeltaY);
            if (gPlayerMotionCategory != 4) {
                gLevelCameraVerticalSpeedAccumulator -=
                    gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex];
                gLevelCameraVerticalSpeedHistory[gLevelCameraVerticalSpeedHistoryIndex] = speedY;
                gLevelCameraVerticalSpeedAccumulator += speedY;
                gLevelCameraVerticalSpeedHistoryIndex = (gLevelCameraVerticalSpeedHistoryIndex + 1) & 0x1f;
                speedY = gLevelCameraVerticalSpeedAccumulator >> 5;
            }
        } else {
            gLevelCameraVerticalFollowTarget = screenY;
        }
    }

    if (gLevelCameraVerticalFollowTarget == screenY && gCameraVerticalFollowTransitionState == 1) {
        gCameraVerticalFollowTransitionState = 2;
    }

    targetX = gLevelCameraHorizontalFollowTarget;
    targetY = gLevelCameraVerticalFollowTarget;
    if (gPlayerMotionCategory == 5) {
        targetX = 0xa00000;
        targetY = 0x780000;
        speedY = 0x140000;
        speedX = 0x140000;
    }

    screenX -= targetX;
    screenY -= targetY;

    absoluteScreenY = abs(screenY);
    if (abs(screenX) > speedX) {
        screenX = (screenX > 0) ? speedX : -speedX;
    }
    if (speedY < absoluteScreenY) {
        screenY = (screenY > 0) ? speedY : -speedY;
    }

    if (gObject259CameraScrollOffset != 0) {
        if (gObject259CameraScrollOffset != 0x7fffffff) {
            gCameraXPosition += gObject259CameraScrollOffset;
        }
    } else {
        gCameraXPosition += screenX;
    }

    if (gCameraPlayerVerticalOffset != 0) {
        if (gCameraPlayerVerticalOffset != 0x7fffffff) {
            gCameraYPosition += gCameraPlayerVerticalOffset;
        }
    } else {
        gCameraYPosition += screenY;
    }

    if (gCameraXPosition < 0) {
        gCameraXPosition = 0;
    }
    if (gCameraYPosition < 0) {
        gCameraYPosition = 0;
    }

    if (gCameraXPosition >= static_cast<int32_t>(gex::archive_word(gBlockAnims->map + 4)) - 0x1400000) {
        gCameraXPosition = static_cast<int32_t>(gex::archive_word(gBlockAnims->map + 4)) - 0x1410000;
    }
    if (gCameraYPosition >= static_cast<int32_t>(gex::archive_word(gBlockAnims->map + 8)) - 0xf00000) {
        gCameraYPosition = static_cast<int32_t>(gex::archive_word(gBlockAnims->map + 8)) - 0xf10000;
    }

    gCameraBarrierHorizontalCrossing = gCameraXPosition - gCameraBarrierPreviousDeltaX;
    gCameraBarrierVerticalCrossing = gCameraYPosition - gCameraBarrierPreviousDeltaY;
}
}