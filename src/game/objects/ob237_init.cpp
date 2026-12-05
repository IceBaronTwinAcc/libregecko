#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/engine/debug.h"
#include "gex/game/globals.h"
extern "C" {
extern char gObject237LevelResourceErrorText[];
extern char gObject237EffectResourceErrorText[];
extern char gObject237InvalidResourceTypeText[];

void player_effect_resource_loader_init(GXObject *object) {
    int32_t dataID = object->gob_work0;
    int32_t subID;
    void **slot;
    switch (dataID) {
    case 1:
        subID = object->gob_work1;
        if ((subID >= 0) && (subID < 4)) {
            slot = &gPlayerLevelResourcePointers[subID];
            if (*slot != 0) {
                assert_fail(reinterpret_cast<const char *>(gObject237EffectResourceErrorText), subID);
                GOB_RemoveObject(object);
                return;
            }
            *slot = object->load_data();
            GOB_RemoveObject(object);
            return;
        }
        assert_fail(reinterpret_cast<const char *>(gObject237InvalidResourceTypeText), subID);
        GOB_RemoveObject(object);
        return;
    case 2:
        gSplashGlob = object->load_data();
        GOB_RemoveObject(object);
        return;
    case 3:
        gPlayerBubbleGlob = object->load_data();
        GOB_RemoveObject(object);
        return;
    case 4:
        gPlayerEffectResourcePointers[object->gob_work1] = object->load_data();
        GOB_RemoveObject(object);
        return;
    default:
        TracePrintf_Debug(reinterpret_cast<const char *>(gObject237LevelResourceErrorText), dataID);
        GOB_RemoveObject(object);
        return;
    }
}
[[maybe_unused]] static void (*volatile gObject237InitializationCallbackReference)(GXObject *) =
    player_effect_resource_loader_init;
}