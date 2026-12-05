#include "gex/game/gob.h"
#include "gex/game/object.h"

#include "gex/game/globals.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

extern "C" int gLevelCameraFollowSpeedLimit;

extern "C" void CameraDoIt(GXObject *object) {
    int value;
    GXObject *scriptedEffect;

    if (OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(object)) == 0) {
        switch (object->gob_work0) {
        case 1:
            value = object->gob_work1 + 1;
            object->gob_work1 = value;
            if (value <= gLevelCameraFollowSpeedLimit)
                break;
            object->gob_work1 = 0;
            value = object->gob_currentFrameIndex + 1;
            object->gob_currentFrameIndex = value;
            if (value <= 7)
                break;
            object->gob_work0 = 10;
            object->gob_currentFrameGroup = 1;
            object->gob_currentFrameIndex = 0;
            return;

        case 2:
            if (gObjectFadeRemovalPending != 0)
                break;
            value = object->gob_work3;
            if (value == 0) {
                value++;
                object->gob_work3 = value;
                snd_play_object_sound_default(reinterpret_cast<void **>(object), 0xc4);
            }
            value = object->gob_work1 + 1;
            object->gob_work1 = value;
            if (value <= gLevelCameraFollowSpeedLimit)
                break;
            object->gob_work1 = 0;
            value = object->gob_currentFrameIndex + 1;
            object->gob_currentFrameIndex = value;
            if (value <= 8)
                break;
            object->gob_work0 = 3;
            object->gob_currentFrameIndex = 0;
            object->gob_currentFrameGroup = 2;
            return;

        case 3:
            if ((int)gLevelStartDoorFlags[gTransitionLevelId] == object->gob_work7)
                break;
            object->gob_work0 = 0;
            object->gob_currentFrameIndex = 0;
            object->gob_currentFrameGroup = 0;
            return;

        case 10:
            value = object->gob_work1 + 1;
            object->gob_work1 = value;
            if (value <= gLevelCameraFollowSpeedLimit)
                break;
            object->gob_work1 = 0;
            value = object->gob_currentFrameIndex + 1;
            object->gob_currentFrameIndex = value;
            if (value != 2)
                break;
            object->gob_work0 = 2;
            scriptedEffect = GOB_AddObject(0x5c, object->gob_xpos, object->gob_ypos, object->load_data());
            if (scriptedEffect != 0) {
                scriptedEffect->set_draw_fn(&object_draw_scripted_scale_and_fade);
                scriptedEffect->gob_currentFrameGroup = 3;
                GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(scriptedEffect), 9);
                gObjectFadeRemovalPending = 1;
                object->gob_work0 = 2;
                snd_play_object_sound_default(reinterpret_cast<void **>(object), 0xc3);
            }
            break;
        }
    }
}