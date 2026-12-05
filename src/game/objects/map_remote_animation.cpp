#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/render_api.h"
#include "gex/game/level_api.h"

// --- map_remote_animation_do_it_section ---
extern "C" {

extern int gRemoteAnimationStartFrameByLevel[];
extern int gRemoteAnimationFrameCountByLevel[];
extern int gRemoteCollectedAnimationStartFrame;
extern int gRemoteCollectedAnimationFrameCount;
extern int gRemoteCollectedAnimationFrame;
extern int gRemoteCollectedAnimationLength;
extern unsigned int gRemoteCollectionSparkFrame;
extern int gRemoteSparkAnimationLength;
GXObject *GOB_FindWithWork0(int type, int work0);

void map_remote_animation_do_it(GXObject *gob) {
    GXObject *other;
    int level;
    int index;
    int32_t *frame;
    int anim;
    unsigned int state;
    if (gob->gob_work5 & 0x20) {
        other = GOB_FindWithWork0(0xdc, gob->gob_work1 & 0xffff);
        level = other->gob_work1;
        index = gLevelEntryMetadataTable[level].info & 0xf;
        if ((other->gob_work3 & 0x200) && (other->gob_work3 & 0x400) && (gLevelRemoteCollectionFlags[level] & 3) != 3) {
            state = (gob->gob_work5 & ~0xff) | 0x11;
            frame = &gob->gob_currentFrameIndex;
            *frame = -1;
            gob->gob_work5 = state;
            if (other->gob_work3 & 0x40000000)
                gob->gob_work5 = state | 0x40;
        } else if (gLevelRemoteCollectionFlags[level] & 2) {
            state = (gob->gob_work5 & ~0xff) | 5;
            frame = &gob->gob_currentFrameIndex;
            gob->gob_work5 = state;
            if (other->gob_work3 & 0x40000000) {
                *frame = -1;
                gob->gob_work5 = state | 0x40;
            } else {
                *frame = gRemoteCollectedAnimationStartFrame;
                gob->gob_work2 = (gRemoteCollectedAnimationFrameCount + *frame - 1) << 16 | (*frame & 0xffff);
                gob->gob_work4 = (gob->gob_work4 & ~0xffff) | 0x4000;
            }
        } else if (gLevelRemoteCollectionFlags[level] & 1) {
            state = (gob->gob_work5 & ~0xff) | 3;
            frame = &gob->gob_currentFrameIndex;
            gob->gob_work5 = state;
            if (other->gob_work3 & 0x40000000) {
                *frame = -1;
                gob->gob_work5 = state | 0x40;
            } else {
                anim = gRemoteAnimationStartFrameByLevel[index];
                *frame = anim;
                gob->gob_work2 = (gRemoteAnimationFrameCountByLevel[index] + anim - 1) << 16 | (anim & 0xffff);
                gob->gob_work4 = (gob->gob_work4 & ~0xffff) | 0x4000;
                *frame = anim + other->gob_work0 % gRemoteAnimationFrameCountByLevel[index];
                gob->gob_work7 = (UTL_ReallyRandom32() & 0x5f) << 16;
            }
            gob->gob_work6 &= 0xffff;
        } else {
            state = (gob->gob_work5 & ~0xff) | 1;
            frame = &gob->gob_currentFrameIndex;
            gob->gob_work5 = state;
            if (other->gob_work3 & 0x40000000) {
                *frame = -1;
                gob->gob_work5 = state | 0x40;
            } else {
                *frame = gRemoteAnimationStartFrameByLevel[0];
                gob->gob_work2 = (gRemoteAnimationFrameCountByLevel[0] + *frame - 1) << 16 | (*frame & 0xffff);
                gob->gob_work4 = (gob->gob_work4 & ~0xffff) | 0x4000;
                gob->gob_work7 = (UTL_ReallyRandom32() & 0x5f) << 16;
            }
        }
        gob->gob_work1 = (gob->gob_work1 & (unsigned)0xffff) | level << 16;
        gob->gob_work6 = (gob->gob_work6 & 0xffff0000) | (index & 0xf);
        gob->gob_work3 = static_cast<unsigned int>(*frame) << 16;
        return;
    }
    if ((gob->gob_work5 & 0xf) == 1 && (gLevelRemoteCollectionFlags[static_cast<uint32_t>(gob->gob_work1) >> 16] & 1)) {
        if (gob->gob_work5 & 0x40) {
            gob->gob_currentFrameIndex = -1;
            gob->gob_work5 = (gob->gob_work5 & ~0xff) | 3;
        } else {
            SND_PlaySoundNoPosition(0x9b, 0xff);
            gob->gob_currentFrameIndex = gRemoteCollectedAnimationFrame;
            if (gob->gob_work5 & 0x10)
                RezInObject(gob);
            gob->gob_work5 = (gob->gob_work5 & ~0xff) | 2;
            anim = gob->gob_currentFrameIndex;
            gob->gob_work2 = (gRemoteCollectedAnimationLength + anim - 1) << 16 | (anim & 0xffff);
            gob->gob_work4 = (gob->gob_work4 & ~0xffff) | 0x8000;
            gob->gob_work3 = anim << 16;
        }
        gob->gob_work6 &= 0xffff;
        return;
    }
    if ((gob->gob_work5 & 0xf) == 3 && (gLevelRemoteCollectionFlags[static_cast<uint32_t>(gob->gob_work1) >> 16] & 2)) {
        if (gob->gob_work5 & 0x40) {
            gob->gob_work5 = (gob->gob_work5 & ~0xff) | 3;
            gob->gob_currentFrameIndex = -1;
            return;
        }
        SND_PlaySoundNoPosition(0x97, 0xff);
        gob->gob_work5 = (gob->gob_work5 & ~0xff) | 4;
        anim = gRemoteCollectionSparkFrame;
        gob->gob_currentFrameIndex = anim;
        gob->gob_work2 = (gRemoteSparkAnimationLength + anim - 1) << 16 | (anim & 0xffff);
        gob->gob_work4 = (gob->gob_work4 & ~0xffff) | 0x4000;
        gob->gob_work3 = anim << 16;
        gob->gob_work7 = 0;
    }
}
}

// --- map_remote_animation_draw_section ---
extern "C" {

extern int gRemoteCollectedAnimationFrame, gRemoteCollectedAnimationStartFrame, gRemoteCollectedAnimationFrameCount;
extern int gRemoteAnimationRectByVariant[];
extern int gRemoteAnimationStartFrameByLevel[];
extern int gRemoteAnimationFrameCountByLevel[];
extern int gRemoteFadeFrameByVariant[];
extern int gRemoteAlternateFadeFrameByVariant[];
extern int gRemoteFadeFrameCountByVariant[];
extern int gRemoteAlternateFadeFrameCountByVariant[];

GXObject *GOB_FindFirstWithType(int);
void map_remote_animation_draw(GXObject *gob) {
    int saved, frame, i;
    if ((gob->gob_work5 & 0xf) == 2 && !(gob->gob_work3 & 0xffff) &&
        !((gob->gob_currentFrameIndex - gRemoteCollectedAnimationFrame) & 7))
        SND_PlaySoundNoPosition(0x98, 0xff);
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    if ((gob->gob_work5 & 0xf) == 3 || ((gob->gob_work5 & 0xf) == 6 && ((gob->gob_work5 >> 8) & 0xf) == 3)) {
        saved = gob->gob_rect;
        frame = gob->gob_currentFrameIndex;
        gob->gob_rect = gRemoteAnimationRectByVariant[gob->gob_work6 >> 24];
        if (gob->gob_work0 == 1)
            gob->gob_currentFrameIndex = 0xa5;
        else
            gob->gob_currentFrameIndex = 0x97;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        gob->gob_currentFrameIndex = frame;
        gob->gob_rect = saved;
        gob->gob_work6 += 0x1000000;
        if (gob->gob_work6 >> 24 >= 2)
            gob->gob_work6 &= 0xffff;
    }
    if (gob->gob_work4 & 0xffff) {
        gob->gob_work3 += gob->gob_work4 & 0xffff;
        if ((int)(gob->gob_work2 & 0xffff0000) < (int)(gob->gob_work3 & 0xffff0000)) {
            if ((gob->gob_work5 & 0xf) == 2) {
                SND_PlaySoundNoPosition(gLevelMapLevelIconFrames[gob->gob_work6 & 0xf], 0xff);
                gob->gob_work5 = (gob->gob_work5 & ~0xff) | 3;
                gob->gob_work3 = gRemoteAnimationStartFrameByLevel[gob->gob_work6 & 0xf];
                gob->gob_work2 = (gRemoteAnimationFrameCountByLevel[gob->gob_work6 & 0xf] + gob->gob_work3 - 1) << 16 |
                                 (gob->gob_work3 & 0xffff);
                gob->gob_work3 <<= 16;
                gob->gob_work7 = (UTL_ReallyRandom32() & 0x5f) << 16;
            } else if ((gob->gob_work5 & 0xf) == 4) {
                gob->gob_work5 = (gob->gob_work5 & ~0xff) | 5;
                gob->gob_work3 = gRemoteCollectedAnimationStartFrame;
                gob->gob_work2 =
                    (gRemoteCollectedAnimationFrameCount + gob->gob_work3 - 1) << 16 | (gob->gob_work3 & 0xffff);
                gob->gob_work3 <<= 16;
            } else if ((gob->gob_work5 & 0xf) == 6) {
                if (((gob->gob_work5 >> 8) & 0xf) == 3) {
                    gob->gob_work5 = (gob->gob_work5 & ~0xff) | 3;
                    gob->gob_work2 = (gRemoteAnimationFrameCountByLevel[gob->gob_work6 & 0xf] +
                                      gRemoteAnimationStartFrameByLevel[gob->gob_work6 & 0xf] -
                                      1) << 16 |
                                     (gRemoteAnimationStartFrameByLevel[gob->gob_work6 & 0xf] & 0xffff);
                } else {
                    gob->gob_work5 = (gob->gob_work5 & ~0xff) | 1;
                    gob->gob_work2 = (gRemoteAnimationFrameCountByLevel[0] + gRemoteAnimationStartFrameByLevel[0] - 1)
                                         << 16 |
                                     (gRemoteAnimationStartFrameByLevel[0] & 0xffff);
                }
                gob->gob_work3 = gob->gob_work7;
                gob->gob_work7 = (UTL_ReallyRandom32() & 0x5f) << 16;
            } else
                gob->gob_work3 = static_cast<unsigned int>(gob->gob_work2) << 16;
        }
        i = gob->gob_work5 & 0xf;
        if (i == 3) {
            gob->gob_work7 -= gob->gob_work4 & 0xffff;
            if (gob->gob_work7 < (gob->gob_work4 & 0xffff)) {
                if (i == 3) {
                    if (!((GOB_FindFirstWithType(0xdf)->gob_work1 ^ gob->gob_work1) & 0xffff))
                        SND_PlaySoundNoPosition(0x9c, 0xff);
                    i = gob->gob_work6 & 0xf;
                } else
                    i = 0;
                gob->gob_work7 = gob->gob_work3;
                gob->gob_work5 = (gob->gob_work5 & ~0xf00) | ((gob->gob_work5 & 0xf) << 8);
                gob->gob_work5 = (gob->gob_work5 & ~0xff) | 6;
                if (gob->gob_work0 == 1) {
                    gob->gob_work3 = gRemoteFadeFrameByVariant[i];
                    gob->gob_work2 =
                        (gRemoteFadeFrameCountByVariant[i] + gob->gob_work3 - 1) << 16 | (gob->gob_work3 & 0xffff);
                } else {
                    gob->gob_work3 = gRemoteAlternateFadeFrameByVariant[i];
                    gob->gob_work2 = (gRemoteAlternateFadeFrameCountByVariant[i] + gob->gob_work3 - 1) << 16 |
                                     (gob->gob_work3 & 0xffff);
                }
                gob->gob_work3 <<= 16;
            }
        }
        gob->gob_currentFrameIndex = gob->gob_work3 >> 16;
    }
}
}

// --- map_remote_animation_init_section ---
extern "C" {
extern "C" void map_remote_animation_init(GXObject *gob) {
    gob->gob_currentFrameIndex = static_cast<int32_t>(0xffffffff);
    gob->gob_currentFrameGroup = static_cast<int32_t>(1);
    if (gob->gob_work0 != 1) {
        gob->gob_currentFrameGroup = 0;
    }
    gob->gob_work5 = static_cast<int32_t>((((unsigned int)gob->gob_work5 & 0xffffff20) | 0x20));
}
}
