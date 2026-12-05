#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/audio_api.h"
#define TracePrintf_Debug EngineDebug_TracePrintf_Debug
#include "gex/engine/debug.h"
#undef TracePrintf_Debug
#include "gex/game/object.h"
#include "gex/engine/quarter_sine.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/core_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

namespace {
GXObject **boss_dive_slots() {
    return reinterpret_cast<GXObject **>(&::gBossDiveObjectSlots[0]);
}
GXObject *&object_315_head() {
    return *reinterpret_cast<GXObject **>(&::gObject315Head);
}
} // namespace

// --- object_307_init ---
extern "C" {

extern "C" void GFX_Fade(int, int, int, int, int, int, int);

extern "C" void object_307_init(GXObject *object, int isCleanup) {
    if (isCleanup == 0) {
        if (gObject307FadeController == 0) {
            object->gob_removeRadius = 0x30000000;
            gObject307FadeController = object;
        }
        object->gob_work1 = 0;
        return;
    }
    if (object == gObject307FadeController) {
        gObject307FadeController = 0;
        gObject307VisibleObjectCount = 0;
        GFX_Fade(0, 0, 0xff, 0, 0xff, 0, 0xff);
    }
}
}

// --- object_308_draw_stub ---
extern "C" {
extern "C" void object_308_draw_stub() {}
}

// --- object_308_init_stub ---
extern "C" {
extern "C" void object_308_init_stub() {}
}

// --- object_308_update_stub ---
extern "C" {
extern "C" void object_308_update_stub() {}
}

// --- object_315_collect_rows_in_camera_range ---
extern "C" int kHuntDiveCoordinates[100][2];
extern "C" int gObject307MotionPairTable[5][2];

extern "C" void hunt_dive_inner_primary(int *firstX, int *firstY, int *secondX, int *secondY) {
    int low;
    int high;
    int count;
    int (*candidatePairs)[2];
    int (*selectedPairs)[2];
    int row;
    int column;
    int firstIndex;
    int secondIndex;

    low = (gCameraYPosition >> 0x15) - 1;
    high = low + 8;
    count = 0;
    candidatePairs = kHuntDiveCoordinates;
    selectedPairs = gObject307MotionPairTable;
    while (candidatePairs < kHuntDiveCoordinates + 100) {
        row = (*candidatePairs)[1];
        if (high < row)
            break;
        if (low <= row && selectedPairs < gObject307MotionPairTable + 5) {
            column = (*candidatePairs)[0];
            ++selectedPairs;
            ++count;
            selectedPairs[-1][0] = column;
            selectedPairs[-1][1] = row;
        }
        ++candidatePairs;
    }

    if (count > 1) {
        firstIndex = crt_generate_rand() % count;
        do {
            secondIndex = crt_generate_rand() % count;
        } while (secondIndex == firstIndex);
        *firstX = gObject307MotionPairTable[firstIndex][0];
        *firstY = gObject307MotionPairTable[firstIndex][1];
        *secondX = gObject307MotionPairTable[secondIndex][0];
        *secondY = gObject307MotionPairTable[secondIndex][1];
    } else {
        *firstX = -1;
        *firstY = -1;
        *secondX = -1;
        *secondY = -1;
    }
}

// --- object_315_draw_attached_segments ---
extern "C" {
extern int gObject307SegmentMotionTable[8][4];
void object_315_draw_attached_segments(GXObject *object) {
    auto entries = gObject307SegmentMotionTable;
    GXObject **objects = boss_dive_slots();
    do {
        int value = (*entries)[0];
        int segmentOffset = (value >> 8) * 0xa0;
        object->gob_xScale = ((int)((value / 0x60) & 0xffffff01) >> 1) + 0x10000;
        object->gob_xpos = (*objects)->gob_xpos + segmentOffset;
        object->gob_ypos = (*objects)->gob_ypos + segmentOffset;
        object->gob_angle = (*objects)->gob_angle;
        object->gob_currentFrameGroup = (*objects)->gob_currentFrameGroup;
        object->gob_currentFrameIndex = (*objects)->gob_currentFrameIndex;
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(object));
        objects++;
        entries++;
    } while (entries < gObject307SegmentMotionTable + 8);
}
}

// --- object_315_lookup_heading_for_grid_offset ---
extern "C" int gTurtleBossDistanceLookupTable[17 * 17];

extern "C" int object_315_lookup_heading_for_grid_offset(int gridX, int gridY) {
    return gTurtleBossDistanceLookupTable[gridY * 17 + gridX + 144] << 0x10;
}

// --- object_315_record_segment_motion_history ---
extern "C" {
extern int object_behavior_parameter_table[8][3];
extern int gObject307SegmentCoordinates[8][4], gObject307SegmentMotionTable[8][4];
unsigned int math_sample_half_turn_wave_over_interval(int a, int b, int c);
void object_315_record_segment_motion_history(GXObject *gob) {
    int segmentIndex;
    GXObject *segment;
    int diveDepth;
    segmentIndex = gob->gob_work1;
    segment = boss_dive_slots()[segmentIndex];
    object_behavior_parameter_table[segmentIndex][2] = object_behavior_parameter_table[segmentIndex][1];
    object_behavior_parameter_table[segmentIndex][1] = object_behavior_parameter_table[segmentIndex][0];
    object_behavior_parameter_table[segmentIndex][0] = segment->gob_work2;
    gObject307SegmentCoordinates[segmentIndex][2] = gObject307SegmentCoordinates[segmentIndex][0];
    gObject307SegmentCoordinates[segmentIndex][3] = gObject307SegmentCoordinates[segmentIndex][1];
    gObject307SegmentCoordinates[segmentIndex][0] = gob->gob_xold;
    gObject307SegmentCoordinates[segmentIndex][1] = gob->gob_yold;
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gObject307SegmentMotionTable[segmentIndex][3] = gObject307SegmentMotionTable[segmentIndex][2];
    gObject307SegmentMotionTable[segmentIndex][2] = gObject307SegmentMotionTable[segmentIndex][1];
    gObject307SegmentMotionTable[segmentIndex][1] = gObject307SegmentMotionTable[segmentIndex][0];
    if (segmentIndex > 0)
        gObject307SegmentMotionTable[segmentIndex][0] = gObject307SegmentMotionTable[segmentIndex - 1][3];
    else if (gObject315DivePhase != 5)
        gObject307SegmentMotionTable[segmentIndex][0] =
            (math_sample_half_turn_wave_over_interval(0, gObject315DiveHeading, gObject307SegmentMotionPhase) &
             0xffffff00) *
            0x60;
    else {
        diveDepth = gObject307SegmentMotionPhase;
        if (diveDepth > 0x600000)
            diveDepth = 0x600000;
        gObject307SegmentMotionTable[segmentIndex][0] = diveDepth;
    }
    if (segmentIndex > 0 && gObject315DivePhase != 5) {
        boss_dive_slots()[segmentIndex]->gob_xpos = gObject307SegmentCoordinates[segmentIndex - 1][2];
        boss_dive_slots()[segmentIndex]->gob_ypos = gObject307SegmentCoordinates[segmentIndex - 1][3];
        gob->gob_work2 = object_behavior_parameter_table[segmentIndex - 1][2];
    } else if (segmentIndex > 0 && gObject315DivePhase == 5) {
        boss_dive_slots()[segmentIndex]->gob_xpos = gObject307SegmentCoordinates[segmentIndex - 1][0];
        boss_dive_slots()[segmentIndex]->gob_ypos = gObject307SegmentCoordinates[segmentIndex - 1][1];
        gob->gob_work2 = object_behavior_parameter_table[segmentIndex - 1][2];
    }
}
}

// --- object_315_reset_segment_motion ---
extern "C" {

extern int object_behavior_parameter_table[8][3];
extern int gObject307SegmentCoordinates[8][4], gObject307SegmentMotionTable[8][4];
void object_315_reset_segment_motion(int x, int y) {
    int i;
    for (i = 0; i < 8; i++) {
        object_behavior_parameter_table[i][0] = 0;
        object_behavior_parameter_table[i][1] = 0;
        object_behavior_parameter_table[i][2] = 0;
        boss_dive_slots()[i]->gob_work2 = 0;
        boss_dive_slots()[i]->gob_currentFrameIndex = 0;
        gObject307SegmentCoordinates[i][2] = x;
        gObject307SegmentMotionTable[i][0] = 0;
        gObject307SegmentCoordinates[i][3] = y;
        gObject307SegmentMotionTable[i][1] = 0;
        gObject307SegmentCoordinates[i][0] = x;
        gObject307SegmentMotionTable[i][2] = 0;
        gObject307SegmentCoordinates[i][1] = y;
        boss_dive_slots()[i]->gob_xold = x;
        boss_dive_slots()[i]->gob_yold = y;
        boss_dive_slots()[i]->gob_xpos = x;
        boss_dive_slots()[i]->gob_ypos = y;
    }
}
}

// --- object_315_spawn_scattered_particles ---
extern "C" {

void effect_advance_short_lived_particle(GXObject *gob);

void object_315_spawn_scattered_particles(GXObject *gob) {
    int dx;
    int dy;
    GXObject *drop;
    if (UTL_ReallyRandom(2))
        dy = UTL_ReallyRandom(8) << 16;
    else
        dy = -(UTL_ReallyRandom(8) << 16);
    if (UTL_ReallyRandom(2))
        dx = UTL_ReallyRandom(8) << 16;
    else
        dx = -(UTL_ReallyRandom(8) << 16);
    drop = GOB_AddObject(0x13b, gob->gob_xpos + dx, gob->gob_ypos + dy, gob->load_data());
    if (drop) {
        drop->set_doit_fn(effect_advance_short_lived_particle);
        if (UTL_ReallyRandom(2))
            drop->gob_xVel = UTL_ReallyRandom(0x50000);
        else
            drop->gob_xVel = -UTL_ReallyRandom(0x50000);
        if (UTL_ReallyRandom(2))
            drop->gob_yVel = UTL_ReallyRandom(0x50000);
        else
            drop->gob_yVel = -UTL_ReallyRandom(0x50000);
        drop->gob_currentFrameGroup = 3;
        GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(drop), reinterpret_cast<GXObject *>(gob));
    }
}
}

// --- object_315_tick_voice_and_lock_camera_x ---
extern "C" {
extern int gObject315Timer;
}

extern "C" void object_315_tick_voice_and_lock_camera_x(GXObject *) {
    gObject315Timer = gObject315Timer + 1;
    if (gObject315Timer % 0x3c == 0) {
        VSIT_PlayVoiceSituation(0x25);
    }
    if (gObject315Timer % 0xf0 == 0) {
        VFX_Play(0x25);
    }
    gCameraXPosition = 0x200000;
    gLevelM1PlayLevelStateFlag = 0x200000;
}

// --- object_315_update_dive_motion_and_camera ---

extern "C" int gObject307329FirstAnimationFrames[10], gObject307329SecondAnimationFrames[10],
    gObject307329ThirdAnimationFrames[10], gObject307329FourthAnimationFrames[10];
extern "C" void object_315_record_segment_motion_history(GXObject *);

extern "C" int turtle_boss_lookup_heading_with_quarter_turn(int, int);
extern "C" int math_rotate_angle_back_quarter_turn(int);
extern "C" void object_315_spawn_scattered_particles(GXObject *);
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
extern "C" int hunt_dive_inner_secondary(void) {
    int state, previousDiveProgress, previousAngle, i;
    int sine, cosine, diveRadius;
    GXObject *o = object_315_head();
    object_315_record_segment_motion_history(o);
    state = o->gob_work2;
    if (state > 1) {
        gObject307DiveProgress += gObject307DiveAcceleration;
        if (gObject307DiveProgress < 0x8000)
            gObject307DiveProgress = 0x8000;
        if (gObject315DivePhase == 5) {
            gCameraYPosition = o->gob_ypos - 0xa00000;
            if (gCameraYPosition > 0x26d00000)
                gCameraYPosition = 0x26d00000;
            if (gObject307DiveProgress > 0xf0000)
                gObject307DiveProgress = 0xf0000;
        }
        previousDiveProgress = gObject307SegmentMotionPhase;
        gObject307SegmentMotionPhase += gObject307DiveProgress;
        if (previousDiveProgress < gObject315DiveHeading - 0x20000 &&
            gObject307SegmentMotionPhase >= gObject315DiveHeading - 0x20000)
            snd_play_object_sound_default(reinterpret_cast<void **>(o), 0x13e);
        if (gObject307SegmentMotionPhase >= gObject315DiveHeading - 0x20000)
            o->gob_work2 = 9;
        else if (gObject307SegmentMotionPhase < 0xf0000) {
            snd_play_object_sound_default(reinterpret_cast<void **>(o), 0x13f);
            o->gob_work2 = 2;
        } else if (gObject307SegmentMotionPhase < 0x1e0000)
            o->gob_work2 = 3;
        else if (gObject307SegmentMotionPhase < 0x2d0000)
            o->gob_work2 = 4;
        else if (gObject307SegmentMotionPhase > gObject315DiveHeading - 0xf0000)
            o->gob_work2 = 8;
        else if (gObject307SegmentMotionPhase > gObject315DiveHeading - 0x1e0000)
            o->gob_work2 = 7;
        else if (gObject307SegmentMotionPhase > gObject315DiveHeading - 0x2d0000)
            o->gob_work2 = 6;
        else
            o->gob_work2 = 5;
        if ((gObject315DiveHeading >> 1) < gObject307SegmentMotionPhase && gObject315DivePhase != 5)
            gObject307DiveAcceleration = -0x6000;
        o->gob_currentFrameIndex = gObject307329FirstAnimationFrames[o->gob_work2];
    } else {
        if (state == 1 && gObject315DiveFrameCounter % 5 == 0) {
            if (++o->gob_currentFrameIndex > 3) {
                o->gob_currentFrameIndex = 4;
                o->gob_work2 = 2;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(o),
                                             reinterpret_cast<GXObject *>(boss_dive_slots()[1]));
            }
            return 0;
        }
        if (state == 0) {
            GOB_PutObjectBehindObject(o, gPlayerObject);
            o->gob_currentFrameIndex = 1;
            o->gob_work2 = 1;
            return 0;
        }
    }
    sine = S(gObject315DiveReturnHeading);
    cosine = C(gObject315DiveReturnHeading);
    diveRadius = gObject307SegmentMotionPhase >> 16;
    o->gob_xpos = gObject315DiveOriginX - sine * diveRadius;
    o->gob_ypos = gObject315DiveOriginY + cosine * diveRadius;
    if (gObject315DivePhase == 5) {
        int delta = o->gob_ypos - gObject315DiveOriginY;
        int d = delta & 0xff0000;
        int q = S(d >> 16);
        o->gob_xpos = gObject315DiveOriginX + (15 - (delta >> 24)) * q;
    }
    previousAngle = o->gob_angle;
    o->gob_angle = math_rotate_angle_back_quarter_turn(
        turtle_boss_lookup_heading_with_quarter_turn(o->gob_xpos - o->gob_xold, o->gob_ypos - o->gob_yold));
    {
        int delta = (int)((unsigned int)o->gob_angle - (unsigned int)previousAngle);
        int sign = delta >> 31;
        if ((int)((unsigned int)(delta ^ sign) - (unsigned int)sign) > 0xa0000)
            o->gob_angle = previousAngle;
    }
    for (i = 0; i < 7; i++) {
        GXObject *p = boss_dive_slots()[i + 1];
        object_315_record_segment_motion_history(p);
        if (gObject315DivePhase == 5 && gObject307DiveProgress > 0xc0000)
            p->gob_ypos = boss_dive_slots()[i]->gob_ypos - 0x180000;
        if (i == 1) {
            if (p->gob_work2 >= 3 && p->gob_work2 <= 7) {
                if (++p->gob_currentFrameIndex > 11) {
                    snd_play_object_sound_default(reinterpret_cast<void **>(o), 0x140);
                    p->gob_currentFrameIndex = 3;
                }
            } else
                p->gob_currentFrameIndex = gObject307329FourthAnimationFrames[p->gob_work2];
        } else if (i == 6) {
            p->gob_currentFrameIndex = gObject307329ThirdAnimationFrames[p->gob_work2];
            if (p->gob_work2 > 1 && p->gob_work2 < 9)
                object_315_spawn_scattered_particles(p);
            if (p->gob_work2 == 9)
                return 1;
        } else
            p->gob_currentFrameIndex = gObject307329SecondAnimationFrames[p->gob_work2];
        if (p->gob_work2 <= 1)
            p->gob_angle = o->gob_angle;
        else {
            p->gob_angle = math_rotate_angle_back_quarter_turn(
                turtle_boss_lookup_heading_with_quarter_turn(p->gob_xpos - p->gob_xold, p->gob_ypos - p->gob_yold));
            {
                int delta = (int)((unsigned int)p->gob_angle - (unsigned int)previousAngle);
                int sign = delta >> 31;
                if ((int)((unsigned int)(delta ^ sign) - (unsigned int)sign) > 0xa0000)
                    p->gob_angle = previousAngle;
            }
        }
    }
    return 0;
}

// --- object_321_collision_stub ---
extern "C" {
extern "C" void object_321_collision_stub() {}
}

// --- object_321_draw_stub ---
extern "C" {
extern "C" void object_321_draw_stub() {}
}

// --- object_321_init ---
extern "C" {

extern int gObject307329BossDamageState;

extern "C" void object_321_init(GXObject *object, int isCleanup) {
    if (isCleanup != 0) {
        gHudCountdownValue = 0;
        gHudCollectedItemCount = 0;
        gObject307329PlayerHitFlashState = 0;
        gObject307329BossDamageState = 0;
        return;
    }
    gHudCountdownValue = object->gob_work0;
    object->gob_work1 = 0x1e;
    object->gob_removeRadius = 0x30000000;
}
}

// --- object_321_update ---
extern "C" {

extern "C" void object_321_update(GXObject *object) {
    if (gObject307329PlayerHitFlashState == 2) {
        int remainingDuration = object->gob_work1 - 1;
        object->gob_work1 = remainingDuration;
        if (remainingDuration == 0) {
            gHudCountdownValue -= 1;
            if (gHudCountdownValue == 0) {
                gObject307329PlayerHitFlashState = 3;
            }
            object->gob_work1 = 0x1e;
        }
    }
}
}

// --- object_329_draw_stub ---
extern "C" {
extern "C" void object_329_draw_stub() {}
}

// --- object_329_init ---
extern "C" {
extern "C" void object_329_init(GXObject *object) {
    object->gob_currentFrameIndex = -1;
}
}
