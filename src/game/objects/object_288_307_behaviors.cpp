#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/audio_api.h"
#include "gex/game/core_api.h"
#include "gex/game/player_api.h"

// --- object_288_update_stub ---
extern "C" {
extern "C" void object_288_update_stub() {}
}

// --- object_289_draw_stub ---
extern "C" {
extern "C" void object_289_draw_stub() {}
}

// --- object_289_init_stub ---
extern "C" {
extern "C" void object_289_init_stub() {}
}

// --- object_289_update_stub ---
extern "C" {
extern "C" void object_289_update_stub() {}
}

// --- object_290_draw_stub ---
extern "C" {
extern "C" void object_290_draw_stub() {}
}

// --- object_290_init_stub ---
extern "C" {
extern "C" void object_290_init_stub() {}
}

// --- object_290_update_stub ---
extern "C" {
extern "C" void object_290_update_stub() {}
}

// --- object_291_draw_stub ---
extern "C" {
extern "C" void object_291_draw_stub() {}
}

// --- object_291_init_stub ---
extern "C" {
extern "C" void object_291_init_stub() {}
}

// --- object_291_update_stub ---
extern "C" {
extern "C" void object_291_update_stub() {}
}

// --- object_2_draw_layered_animation ---
extern "C" {
// gObject288307PaletteByVariant: three pixel-colour words, then a frame-group table at +0x18.
extern unsigned int gObject288307PaletteByVariant[];

void object_2_draw_layered_animation(GXObject *gob) {
    unsigned int pixc = gob->gob_rect;
    gob->gob_rect = gObject288307PaletteByVariant[0];
    gob->gob_currentFrameGroup = gObject288307PaletteByVariant[6 + gob->gob_work0] + 1;
    gob->gob_currentFrameIndex = 2;
    GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
    switch (gob->gob_work2 & 3) {
    case 1:
    case 3:
        gob->gob_rect = gObject288307PaletteByVariant[1];
        gob->gob_currentFrameIndex = 0;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        break;
    case 2:
        gob->gob_rect = gObject288307PaletteByVariant[2];
        gob->gob_currentFrameIndex = 1;
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        break;
    }
    gob->gob_rect = pixc;
}
}

// --- object_302_collision ---

extern "C" void object_302_collision(GXObject *object, int *collisionEventState) {
    GXObject *eatenObject;
    if (*collisionEventState == 0)
        return;
    eatenObject = object->hit_object();
    if (current_rider_object != 0)
        return;
    if ((eatenObject->gob_flags & 0x200000) == 0)
        return;
    current_rider_object = eatenObject;
    player_position_caught_object_at_mouth(gPlayerObject);
}

// --- object_303_collision_stub ---
extern "C" {
void object_303_collision_stub(void)

{
    return;
}
}

// --- object_305_draw_stub ---
extern "C" {
extern "C" void object_305_draw_stub() {}
}

// --- object_305_init ---
extern "C" {

extern "C" {
extern int gObject305SoundScheduleFrames[4];
}

extern "C" void object_305_init() {
    gObject305FrameCount = 0;
    gObject305SoundScheduleIndex = 0;
    for (int &frame : gObject305SoundScheduleFrames)
        frame = 0;
}
}

// --- object_305_update ---
extern "C" {

extern int gObject305SoundScheduleFrames[];

extern int gObject305FadeActive;
void GFX_Fade(int, int, int, int, int, int, int);

void object_305_update(GXObject *object) {
    ++gObject305FrameCount;
    if (gObject305SoundScheduleFrames[0] == gObject305FrameCount ||
        gObject305SoundScheduleFrames[1] == gObject305FrameCount ||
        gObject305SoundScheduleFrames[2] == gObject305FrameCount ||
        gObject305SoundScheduleFrames[3] == gObject305FrameCount) {
        SND_PlaySoundNoPosition(0xb5, 0xff);
    }

    if (gObjectPalWaitFadeStateFlag == 0) {
        if (crt_generate_rand() % 900 <= object->gob_work0 && gObject305FadeActive == 0) {
            SND_PlaySoundNoPosition(0xb4, 0xff);
            gObject305SoundScheduleFrames[gObject305SoundScheduleIndex++] = gObject305FrameCount + 30;
            if (gObject305SoundScheduleIndex > 3)
                gObject305SoundScheduleIndex = 0;
            GFX_Fade(1, 255, 0, 255, 0, 255, 0);
            gObject305FadeActive = 1;
        } else if (gObject305FadeActive != 0) {
            GFX_Fade(4, 0, 255, 0, 255, 0, 255);
            gObject305FadeActive = 0;
        }
    }
}
}

// --- object_306_draw_stub ---
extern "C" {
extern "C" void object_306_draw_stub() {}
}

// --- object_306_init ---
extern "C" {
extern void *gObject306TrackedObject;
extern int gObject307VisibleEffectCount;

extern "C" void object_306_init(GXObject *object, int isCleanup) {
    if (isCleanup == 0) {
        if (gObject306TrackedObject == 0) {
            object->gob_removeRadius = 0x30000000;
            gObject306TrackedObject = object;
        }
        object->gob_work1 = 0;
        return;
    }
    if (gObject306TrackedObject == object) {
        gObject306TrackedObject = 0;
        gObject307VisibleEffectCount = 0;
    }
}
}

// --- object_306_update_stub ---
extern "C" {
extern "C" void object_306_update_stub() {}
}

// --- object_307_draw_stub ---
extern "C" {
extern "C" void object_307_draw_stub() {}
}
