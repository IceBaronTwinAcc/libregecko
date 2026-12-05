#include "gex/game/globals.h"

#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include <cstdint>
#include "gex/engine/audio_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/ui_api.h"
extern "C" {
extern int gObject256TallyAnimationStep;
extern int gLevelFinishEffectSpawnY;
void score_set_zero_padded_display_value(int, int);
int music_is_disabled_or_buffer_released(void);
}
extern "C" void level_results_tally_do_it(GXObject *gob) {
    unsigned int flag;
    int found;
    flag = gLevelEntryMetadataTable[gCurrentLevelId].info & 0x200;
    if (gob->gob_work2 & 0xffff0000) {
        switch (gob->gob_work0) {
        case 1:
            if (gob->gob_work3) {
                if (flag)
                    gob->gob_work1 = 0x61a8;
                else if (gob->gob_work1)
                    gob->gob_work1 += gob->gob_work1;
                else
                    gob->gob_work1 = 0xfa;
                AddVisualScore(gob, gob->gob_work1, gob->gob_xpos, gob->gob_ypos);
                SND_PlaySoundNoPosition(0x72, 0xff);
                gob->gob_xpos += 0xe0000;
                score_set_zero_padded_display_value(gob->gob_work0, gob->gob_work1);
                if (!flag) {
                    gPlayerHitPointCount--;
                    gob->gob_work3--;
                } else {
                    gob->gob_work3 = 0;
                    gob->gob_work0 = 2;
                    gob->gob_work1 = 0;
                }
            } else {
                gob->gob_work0 = 2;
                gob->gob_work1 = 0;
                gob->gob_work3 = 2;
            }
            break;
        case 2:
            found = 0;
            if (!flag) {
                for (; gob->gob_work3 >= 0; gob->gob_work3--) {
                    if (gEatenObjectQueue[gob->gob_work3] >= 0)
                        found = 1;
                }
                if (!found) {
                    if (gPlayerMaxHitPoints <= 3) {
                        gob->gob_work0 = 4;
                        gob->gob_xpos = 0x640000;
                        gob->gob_ypos = gLevelFinishEffectSpawnY;
                        gLevelFinishEffectFrameGroup = 0x26;
                        gob->gob_work4 = 0;
                        gLevelFinishEffectLifetime = 9;
                        gLevelFinishEffectVerticalVelocity = 0x40000;
                    } else {
                        gPlayerMaxHitPoints--;
                        found = 1;
                    }
                }
                if (found) {
                    if (gob->gob_work1 >= 0x1f40) {
                        AddVisualScore(gob, gob->gob_work1, gob->gob_xpos, gob->gob_ypos);
                        SND_PlaySoundNoPosition(0x72, 0xff);
                        score_set_zero_padded_display_value(3, gob->gob_work1);
                    } else {
                        if (!gob->gob_work1)
                            gob->gob_work1 = 0x7d0;
                        else
                            gob->gob_work1 += gob->gob_work1;
                        AddVisualScore(gob, gob->gob_work1, gob->gob_xpos, gob->gob_ypos);
                        SND_PlaySoundNoPosition(0x72, 0xff);
                        score_set_zero_padded_display_value(2, gob->gob_work1);
                    }
                    gob->gob_xpos -= 0xe0000;
                } else {
                    gob->gob_work0 = 4;
                    gob->gob_xpos = 0x640000;
                    gob->gob_ypos = gLevelFinishEffectSpawnY;
                    gLevelFinishEffectFrameGroup = 0x26;
                    gob->gob_work4 = 0;
                    gLevelFinishEffectLifetime = 9;
                    gLevelFinishEffectVerticalVelocity = 0x40000;
                }
            } else if (gob->gob_work3 != gPlayerHitPointCount) {
                gPlayerExtraLifeCount++;
                gob->gob_work3++;
                SND_PlaySoundNoPosition(0x72, 0xff);
                score_set_zero_padded_display_value(3, gob->gob_work3);
            } else
                gob->gob_work0 = 4;
            break;
        case 4:
            gPlayerObject->gob_newState = 0xb;
            gob->gob_work0 = 5;
            break;
        case 5:
            if (gPlayerObject->gob_state != 0xb) {
                gob->gob_work0 = 7;
                InitPlayerRun(gPlayerObject);
            }
            break;
        case 7:
            if ((!gLevelMusicLoadState || music_is_disabled_or_buffer_released()) &&
                gPlayerObject->gob_xpos >= 0x1540000) {
                gGameInitializationState = 0;
                gGameLevelFlowState = 1;
                gLevelTransitionRequested = 1;
            }
            break;
        }
        gob->gob_work2 = 0;
    } else
        gob->gob_work2 += gObject256TallyAnimationStep;
}

#include "gex/game/gob.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
extern "C" {
extern int gCollectiblePaletteAnchorX;
extern int gCollectiblePaletteAnchorY;
extern int gCollectiblePaletteColumnSpacing;

void level_results_tally_draw(GXObject *gob) {
    unsigned char frameOffsets[21];
    unsigned int *collectible;
    int x;
    int y;
    int i;
    unsigned int collectibleValue;
    gob->gob_flags2 |= 0x1000000;
    x = gob->gob_xpos;
    y = gob->gob_ypos;
    frameOffsets[0] = 0;
    frameOffsets[1] = 0;
    frameOffsets[2] = 0;
    frameOffsets[3] = 2;
    frameOffsets[4] = 8;
    frameOffsets[5] = 14;
    frameOffsets[6] = 1;
    frameOffsets[7] = 7;
    frameOffsets[8] = 13;
    frameOffsets[9] = 4;
    frameOffsets[10] = 10;
    frameOffsets[11] = 16;
    frameOffsets[12] = 5;
    frameOffsets[13] = 11;
    frameOffsets[14] = 17;
    frameOffsets[15] = 3;
    frameOffsets[16] = 9;
    frameOffsets[17] = 15;
    frameOffsets[18] = 0;
    frameOffsets[19] = 6;
    frameOffsets[20] = 12;
    gob->gob_xpos = gCollectiblePaletteAnchorX;
    gob->gob_ypos = gCollectiblePaletteAnchorY;
    i = 0;
    for (collectible = object256_draw_palette_table; collectible < &object256_draw_palette_table[6];
         collectible++, i++) {
        collectibleValue = *collectible;
        if (collectibleValue != 4 && collectibleValue != 3) {
            gob->gob_currentFrameIndex =
                (gob->gob_work5 + i) % 38 +
                frameOffsets[(gLevelEntryMetadataTable[(int)((collectibleValue & 0xffff00) >> 8)].info & 0xf) * 3 +
                             ((collectibleValue & 0xf000000) >> 24)] *
                    38;
            GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
            gob->gob_xpos += gCollectiblePaletteColumnSpacing;
        }
    }
    gob->gob_currentFrameIndex = -1;
    if (++gob->gob_work5 >= 38)
        gob->gob_work5 = 0;
    gob->gob_xpos = x;
    gob->gob_ypos = y;
}
}

#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/script_api.h"
extern "C" {

extern int gLevelFinishOverlayVerticalOffset;

extern int gObject256TallyAnimationStep;
extern int gLevelFinishEffectSpawnY;

void level_results_tally_init(GXObject *gob) {
    gGameInitializationState = 1;
    gLevelTransitionRequested = 1;
    gLevelMainStateFlag = 0;
    gCameraLevelIntroEnabled = 0;
    gob->gob_work1 = 0;
    gob->gob_work2 = 0;
    gob->gob_work0 = 1;
    gob->set_work_ptr_slot(3, reinterpret_cast<void *>(static_cast<std::uintptr_t>(gPlayerHitPointCount)));
    gob->gob_ypos = gCameraYPosition + gLevelFinishOverlayVerticalOffset + 0x200000;
    gob->gob_xpos = gCameraXPosition + 0xc60000;
    gob->gob_work6 = 0x640000;
    gob->gob_currentFrameIndex = -1;
    gob->gob_work5 = 0;
    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(gob), 4);
    gLevelFinishEffectVerticalVelocity = 0;
    gLevelFinishEffectFrameGroup = 0x25;
    gLevelFinishEffectLifetime = 9;
    gob->gob_work4 = 0;
    gObject256TallyAnimationStep = 0x1999;
    GOB_AddObject(1, 0x640000, gLevelFinishEffectSpawnY, gScriptCurrentGlob);
    gPlayerObject->gob_flags |= 0x80000000u;
}
}
