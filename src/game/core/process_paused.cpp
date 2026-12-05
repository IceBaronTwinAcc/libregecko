#include "gex/engine/audio_api.h"
#include "gex/game/object_api.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/level_api.h"
#include "gex/game/globals.h"
#include "gex/game/object.h"
#include "gex/engine/quarter_sine.h"
extern "C" {

extern int gPlayerPauseEffectScaleXStep;
extern int gPlayerPauseEffectScaleYStep;
extern int gPlayerPauseEffectScale;
extern int gPlayerPauseEffectSpawnCountdown;
extern int gPlayerPauseEffectPaletteByFrame[9];
extern int gPlayerPauseInputEdgeConsumed;
extern int gPlayerPauseInputReleaseSeen;

extern int gPlayerPauseEffectFrameIndex;
extern int gPlayerPauseEffectFacingFlip;
extern int gPlayerPauseEffectXOffsetByFrame[9];
extern int gPlayerPauseEffectYOffsetByFrame[9];
extern int gPlayerPauseEffectScaleByFrame[9];

extern int gPlayerPauseEffectAngleByFrame[9];

extern int gPlayerPauseEffectSpawnIndex;
extern int gPlayerPauseEffectOffsetX;
extern int gPlayerPauseEffectOffsetY;

extern char kStrPlayerRuntimePUE[];

void MUS_PlayMusic(void);
void pause_effect_seed_motion_at_screen_edge(void);
int math_multiply_fixed_16_16(int, int);
void TXT_DrawPrintFP(int, int, const char *, ...);
int TXT_PixelLength(char *);
}

#define Q(a)                                                                                                           \
    ((a) > 128 ? -((a) - 128 > 64 ? gex::quarter_sine(256, -(a)) : gex::quarter_sine(-128, (a)))                       \
               : ((a) > 64 ? gex::quarter_sine(128, -(a)) : gex::quarter_sine(0, (a))))
#define S(a) ((a) < 0 ? -(-(a) > 256 ? Q((-(a)) % 256) : Q(-(a))) : ((a) > 256 ? Q((a) % 256) : Q(a)))
#define C(a)                                                                                                           \
    ((a) + 64 < 0                                                                                                      \
         ? -(-((a) + 64) > 256                                                                                         \
                 ? Q((-((a) + 64)) % 256)                                                                              \
                 : (-((a) + 64) > 128                                                                                  \
                        ? -(-((a) + 64) - 128 > 64 ? gex::quarter_sine(320, (a)) : gex::quarter_sine(-192, -(a)))      \
                        : (-((a) + 64) > 64 ? gex::quarter_sine(192, (a)) : gex::quarter_sine(-64, -(a)))))            \
         : ((a) + 64 > 256                                                                                             \
                ? Q(((a) + 64) % 256)                                                                                  \
                : ((a) + 64 > 128                                                                                      \
                       ? -((a) + 64 - 128 > 64 ? gex::quarter_sine(192, -(a)) : gex::quarter_sine(-64, (a)))           \
                       : ((a) + 64 > 64 ? gex::quarter_sine(64, -(a)) : gex::quarter_sine(64, (a))))))

extern "C" void ProcessPaused(GXObject *playerObject)

{
    void *pauseEffectLoadData;
    unsigned int sineAngleValue;
    int *paletteCursor;
    int fixedPointResult;
    [[maybe_unused]] unsigned int unusedAngleValue;
    int fixedPointResultY;
    int pauseEffectIndexOrResult;
    unsigned int cosineAngleValue;
    char *text;
    GXObject localCopy = *playerObject;
    if (gPlayerPauseInputEdgeConsumed != 0) {
        gPlayerPauseInputEdgeConsumed = 0;
        MUS_Stop();
        pause_effect_seed_motion_at_screen_edge();
        gPlayerPauseEffectFrameIndex = 0;
        gPlayerPauseEffectSpawnIndex = 0;
        gGamePauseEffectSpawnTimer = 0x1518;
    }
    if ((gPlayerPauseInputEdgeConsumed == 0) && (reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] != '\0')) {
        reinterpret_cast<unsigned char *>(&gInputControllers)[0x19] = '\0';
        gPlayerPauseInputReleaseSeen = 1;
    }
    if (gPlayerPauseInputReleaseSeen != 0) {
        gPlayerPauseInputReleaseSeen = 0;
        gLevelPlayerFaceSupportTransitionsStateFlag = 0;
        gPlayerPauseInputEdgeConsumed = 1;
        --gGameWorldFreezeCount;
        MUS_PlayMusic();
        *playerObject = localCopy;
        return;
    }
    if ((((gGamePauseEffectX < 0) || (gGamePauseEffectX >= 0x1400000)) || (gGamePauseEffectY < 0)) ||
        (gGamePauseEffectY >= 0xf00000)) {
        pause_effect_seed_motion_at_screen_edge();
    }
    if (gGamePauseEffectSpawnTimer <= 0) {
        sineAngleValue = gGamePauseEffectAngle & 0xffff0000;
        int angle = (int)gGamePauseEffectAngle >> 16;
        sineAngleValue = S(angle);
        cosineAngleValue = C(angle);
        pauseEffectIndexOrResult = math_multiply_fixed_16_16(cosineAngleValue, 0);
        fixedPointResult = math_multiply_fixed_16_16(sineAngleValue, -gPlayerPauseEffectScaleXStep);
        gGamePauseEffectX = gGamePauseEffectX + (pauseEffectIndexOrResult - fixedPointResult);
        pauseEffectIndexOrResult = math_multiply_fixed_16_16(cosineAngleValue, -gPlayerPauseEffectScaleXStep);
        fixedPointResult = math_multiply_fixed_16_16(sineAngleValue, 0);
        gGamePauseEffectY = gGamePauseEffectY + (pauseEffectIndexOrResult - fixedPointResult);
        sineAngleValue =
            ((-(unsigned int)(gPlayerPauseEffectFacingFlip == 0) & 0x800000) + 0x400000 + gGamePauseEffectAngle) &
            0xff0000;
        int offsetAngle = (int)sineAngleValue >> 16;
        sineAngleValue = S(offsetAngle);
        cosineAngleValue = C(offsetAngle);
        pauseEffectIndexOrResult = math_multiply_fixed_16_16(cosineAngleValue, 0);
        fixedPointResult = math_multiply_fixed_16_16(sineAngleValue, -gPlayerPauseEffectScaleYStep);
        gPlayerPauseEffectOffsetX = (pauseEffectIndexOrResult - fixedPointResult) + gGamePauseEffectX;
        fixedPointResult = math_multiply_fixed_16_16(cosineAngleValue, -gPlayerPauseEffectScaleYStep);
        fixedPointResultY = math_multiply_fixed_16_16(sineAngleValue, 0);
        cosineAngleValue = gGamePauseEffectAngle;
        pauseEffectIndexOrResult = gPlayerPauseEffectFrameIndex;
        fixedPointResult = (fixedPointResult - fixedPointResultY) + gGamePauseEffectY;
        sineAngleValue = (unsigned int)(gPlayerPauseEffectFacingFlip == 0);
        gGamePauseEffectSpawnTimer = gPlayerPauseEffectSpawnCountdown;
        gPlayerPauseEffectFacingFlip = sineAngleValue;
        gPlayerPauseEffectOffsetY = fixedPointResult;
        if (gObject214ActiveInstance != 0) {
            gPlayerPauseEffectYOffsetByFrame[pauseEffectIndexOrResult] = gCameraXPosition + gPlayerPauseEffectOffsetX;
            gPlayerPauseEffectScaleByFrame[pauseEffectIndexOrResult] = cosineAngleValue;
            gPlayerPauseEffectXOffsetByFrame[pauseEffectIndexOrResult] = gCameraYPosition + fixedPointResult;
            if (sineAngleValue == 0) {
                sineAngleValue = playerObject->gob_flags & 0x7fffffff;
            } else {
                sineAngleValue = playerObject->gob_flags | 0x80000000;
            }
            gPlayerPauseEffectAngleByFrame[pauseEffectIndexOrResult] = sineAngleValue;
            ++gPlayerPauseEffectFrameIndex;
            if (gPlayerPauseEffectFrameIndex == 9) {
                gPlayerPauseEffectFrameIndex = 0;
            }
            if (gPlayerPauseEffectSpawnIndex < 9) {
                ++gPlayerPauseEffectSpawnIndex;
            }
            pauseEffectIndexOrResult = 0;
            if (0 < gPlayerPauseEffectSpawnIndex) {
                paletteCursor = gPlayerPauseEffectPaletteByFrame;
                fixedPointResult = gPlayerPauseEffectFrameIndex;
                do {
                    --fixedPointResult;
                    if (fixedPointResult < 0) {
                        fixedPointResult = 8;
                    }
                    ++pauseEffectIndexOrResult;
                    pauseEffectLoadData = gObject214ActiveInstance->load_data();
                    playerObject->gob_currentFrameGroup = 2;
                    playerObject->gob_currentFrameIndex = 1;
                    playerObject->set_load_data(pauseEffectLoadData);
                    playerObject->gob_xpos = gPlayerPauseEffectYOffsetByFrame[fixedPointResult];
                    playerObject->gob_ypos = gPlayerPauseEffectXOffsetByFrame[fixedPointResult];
                    playerObject->gob_angle = gPlayerPauseEffectScaleByFrame[fixedPointResult];
                    playerObject->gob_xScale = gPlayerPauseEffectScale;
                    playerObject->gob_yScale = gPlayerPauseEffectScale;
                    playerObject->gob_flags = gPlayerPauseEffectAngleByFrame[fixedPointResult];
                    playerObject->gob_rect = *paletteCursor++;
                    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(playerObject));
                } while (pauseEffectIndexOrResult < gPlayerPauseEffectSpawnIndex);
            }
        }
    } else {
        --gGamePauseEffectSpawnTimer;
    }
    text = kStrPlayerRuntimePUE;
    fixedPointResult = 0x6e0000;
    pauseEffectIndexOrResult = TXT_PixelLength(kStrPlayerRuntimePUE);
    TXT_DrawPrintFP(0xa00000 - pauseEffectIndexOrResult / 2, fixedPointResult, text);
    switch (gCurrentCheatCode) {
    case 2:
        gCurrentCheatCode = 0xb;
        gPlayerExtraLifeCount = 99;
        gPlayerDeathTransitionPending = 1;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    case 3:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 5;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    case 4:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 4;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    case 5:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 6;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    case 6:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 2;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    case 7:
        gCurrentCheatCode = 0xb;
        gPlayerPendingPickupType = 8;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    case 8:
        gCurrentCheatCode = 0xb;
        gPlayerInvincibilityCheatEnabled = 1;
        gPlayerPauseInputReleaseSeen = 1;
        break;
    }
    *playerObject = localCopy;
    return;
}