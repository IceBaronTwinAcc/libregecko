#include "gex/game/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/game/object.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/gob.h"
#include "gex/game/object_api.h"

// --- collectible_clid ---
extern "C" {

void CollectibleClid(GXObject *collectible, int *param2) {
    if (*param2 != 0 && collectible->gob_work1 == 0) {
        snd_play_object_sound_default(reinterpret_cast<void **>(collectible), 0xe3);
        gHudCollectedItemCount++;
        gCollectibleFlyCount++;
        gCollectibleAnimationTicks++;
        gCollectibleAnimationDelay = 0x14;
        collectible->gob_work1 = 1;
        collectible->gob_currentFrameGroup = 0;
        collectible->gob_currentFrameIndex = 0;
        collectible->gob_flags |= 0x80000;
        if (gCollectibleAnimationTicks >= 0x14) {
            VFX_Play(0x54);
        }
        if (gCollectibleAnimationTicks >= 0xa) {
            VFX_Play(0x41);
            return;
        }
        VFX_Play(0x50);
        VFX_Play(0x12);
    }
}
}

// --- collectible_do_it ---
extern "C" {
extern int gCollectibleAnimationFrame;

void CollectibleDoIt(GXObject *collectible) {
    int32_t animationFrame;
    int countdown;
    collectible->gob_xold = collectible->gob_xpos;
    collectible->gob_yold = collectible->gob_ypos;
    collectible->gob_oldFlags = collectible->gob_flags;
    collectible->gob_oldGroup = collectible->gob_currentFrameGroup;
    collectible->gob_oldIndex = collectible->gob_currentFrameIndex;
    collectible->gob_leftEdge = 0;
    collectible->gob_rightEdge = 0;
    collectible->gob_topEdge = 0;
    collectible->gob_bottomEdge = 0;
    collectible->gob_flags2 =
        static_cast<uint32_t>((((((int)collectible->gob_flags2 * 2) ^ (unsigned int)collectible->gob_flags2) & 0x200) ^
                               (unsigned int)collectible->gob_flags2));
    collectible->gob_flags2 = static_cast<uint32_t>(((unsigned int)collectible->gob_flags2 & 0xfffffeff));
    countdown = OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(collectible));
    if (countdown == 0) {
        if (gCollectibleAnimationFrame != gGameFrameCounter) {
            countdown = gCollectibleAnimationDelay;
            gCollectibleAnimationFrame = gGameFrameCounter;
            if (countdown > 0) {
                --countdown;
                gCollectibleAnimationDelay = countdown;
                if (countdown == 0)
                    gCollectibleAnimationTicks = 0;
            }
        }
        if (collectible->gob_work1 == 0) {
            countdown = (int)collectible->gob_work0 - 1;
            collectible->gob_work0 = static_cast<int32_t>(countdown);
            if (countdown < 0) {
                collectible->gob_work0 = static_cast<int32_t>(2);
                animationFrame = collectible->gob_currentFrameIndex;
                collectible->gob_currentFrameIndex = static_cast<int32_t>(((int)animationFrame + 1));
            }
        } else {
            animationFrame = collectible->gob_currentFrameIndex;
            if (animationFrame == 11) {
                GOB_Remove(reinterpret_cast<GXObject *>(collectible));
            } else {
                collectible->gob_currentFrameIndex = static_cast<int32_t>(((int)animationFrame + 1));
            }
        }
    }
    if (collectible->gob_f114 == -1)
        collectible->gob_f110 = 0;
    collectible->gob_f114 = static_cast<int32_t>(-1);
}
}

// --- collectible_draw ---
extern "C" {
extern "C" void CollectibleDraw(void *collectible) {
    GOB_DisplayObject(reinterpret_cast<GXObject *>(collectible));
}
}

// --- collectible_init ---
extern "C" {
extern "C" void CollectibleInit(GXObject *collectible) {
    collectible->gob_currentFrameGroup = 1;
}
}

// --- collectible_reset ---
extern "C" {

extern "C" void CollectibleReset(void) {
    for (int i = 0; i < 6; i++)
        object256_draw_palette_table[i] = 4;
}
}
