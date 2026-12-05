#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/level_entry.h"
#include "gex/game/object.h"
#include "gex/engine/native_lists.h"
#include "gex/game/object_storage.h"

#include "gex/engine/globals.h"
#include "gex/engine/debug.h"
#include "gex/engine/render_api.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/engine/script_api.h"

// --- remote_clid ---
extern "C" {

extern int gRemoteSparkFrameGroup;
extern int gRemoteSparkPositionSpread;
extern int gRemoteSparkHorizontalSpeed;
extern int gRemoteSparkVerticalSpeed;

void RemoteClid(GXObject *gob) {
    GXObject *sparkObject;
    int i;
    [[maybe_unused]] int sign;
    [[maybe_unused]] int speed;
    CollectAnItem((gob->gob_work2 << 16 | gob->gob_work0) << 8 | gob->gob_work1);
    gRemoteCollectionTimer = 1;
    snd_play_object_sound_default(reinterpret_cast<void **>(gob), 0xac);
    for (i = 0; i < 20; i++) {
        sparkObject = GOB_AddObject(0x5c, gob->gob_xpos + (UTL_ReallyRandom(gRemoteSparkPositionSpread) << 16),
                                    gob->gob_ypos + ((UTL_ReallyRandom(gRemoteSparkPositionSpread) - 16) << 16),
                                    gScriptCurrentGlob);
        if (sparkObject) {
            sparkObject->gob_flags |= 0xc000;
            sparkObject->gob_maxxVel = 0x7fff0000;
            sparkObject->gob_xVel = (gRemoteSparkHorizontalSpeed + UTL_ReallyRandom(gRemoteSparkHorizontalSpeed)) *
                                    (UTL_ReallyRandom(2) ? -1 : 1);
            sparkObject->gob_maxyVel = 0x7fff0000;
            sparkObject->gob_yVel = (UTL_ReallyRandom(2) ? -1 : 1) *
                                    (UTL_ReallyRandom(gRemoteSparkVerticalSpeed) + gRemoteSparkVerticalSpeed);
            sparkObject->gob_currentFrameGroup = 0x20;
            sparkObject->gob_work0 = gRemoteSparkFrameGroup;
            sparkObject->gob_state = 0x30;
            GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(sparkObject), reinterpret_cast<GXObject *>(gob));
        }
    }
    if (gob->gob_work5) {
        gob->gob_work6 = 0x28;
        gob->set_clid_fn(static_cast<GXClidCallback>(nullptr));
    } else
        GOB_Remove(reinterpret_cast<GXObject *>(gob));
}
}

// --- remote_do_it ---
extern "C" {

extern int gRemoteAnimationFrameDelay;

int GOB_LandedOnContours(GXObject *gob, int offset);
void ClearStartDoor(void);
void RemoteDoIt(GXObject *gob) {
    gob->gob_xold = gob->gob_xpos;
    gob->gob_yold = gob->gob_ypos;
    gob->gob_oldFlags = gob->gob_flags;
    gob->gob_oldGroup = gob->gob_currentFrameGroup;
    gob->gob_oldIndex = gob->gob_currentFrameIndex;
    gob->gob_leftEdge = 0;
    gob->gob_rightEdge = 0;
    gob->gob_topEdge = 0;
    gob->gob_bottomEdge = 0;
    gob->gob_flags2 = (gob->gob_flags2 & ~0x200u) | ((gob->gob_flags2 & 0x100u) << 1);
    gob->gob_flags2 &= ~0x100u;
    if (!OBI_CheckRemoveObject(reinterpret_cast<GXObject *>(gob))) {
        if (gob->gob_work5 == 1) {
            gob->gob_yVel = -0x30000;
            gob->gob_yAccl = 0xa000;
            gob->gob_xScale = 0xa000;
            gob->gob_yScale = 0xa000;
            gob->gob_work5 = 2;
        } else if (gob->gob_work5 == 2) {
            gob->gob_yVel += gob->gob_yAccl;
            if (gob->gob_yVel > 0xf0000)
                gob->gob_yVel = 0xf0000;
            gob->gob_ypos += gob->gob_yVel;
            gob->gob_xScale = (0x30000 - gob->gob_yVel) >> 4;
            if (gob->gob_xScale < 0)
                gob->gob_xScale = 0;
            gob->gob_yScale = gob->gob_xScale = 0x10000 - gob->gob_xScale;
            if (GOB_LandedOnContours(gob, 0xc0000)) {
                gob->gob_yVel = 0;
                gob->gob_yAccl = 0;
                gob->gob_work5 = 0xff;
            }
        } else if (gob->gob_work5 == 3) {
            gob->gob_work5 = 4;
            RezInObject(gob);
        }
        if (gob->gob_work5 && !--gob->gob_work6) {
            gGameLevelFlowState = 5;
            gLevelRemoteCollectionFlags[gCurrentLevelIndex] |= 2;
            gCurrentLevelIndex = gob->gob_work3;
            gLevelTransitionRequested = 1;
            gLevelEntryMetadataTable[0x44].info |= 0x200;
            ClearStartDoor();
            GOB_Remove(reinterpret_cast<GXObject *>(gob));
        }
        if (--gob->gob_work4 < 0 && (!gob->gob_work5 || gob->gob_work6 < 0)) {
            gob->gob_work4 = gRemoteAnimationFrameDelay;
            gob->gob_currentFrameIndex++;
        }
    }
    if (gob->gob_f114 == -1)
        gob->gob_f110 = 0;
    gob->gob_f114 = -1;
}
}

// --- remote_draw ---
extern "C" {

extern "C" void RemoteDraw(GXObject *gob) {
    if (gob->gob_work5 == 0) {
        GOB_DisplayObject(reinterpret_cast<GXObject *>(gob));
        return;
    }
    if (gob->gob_work6 < 0) {
        GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    }
}
}

// --- remote_find_with_level ---
extern "C" {

// VC4 orders commutative operands/registers by internal symbol numbering,

GXObject *RemoteFindWithLevel(int levelId) {
    GXObject *currentObject;
    auto *objectList = gLevelObjectLists;
    do {
        currentObject = static_cast<GXObject *>(gex::list_pointer(objectList, 0));
        while (currentObject->next()) {
            if (currentObject->gob_type == 0xdc && currentObject->gob_work1 == levelId)
                return currentObject;
            currentObject = currentObject->next();
        }
        ++objectList;
    } while (objectList != gLevelObjectLists + 10);
    return 0;
}
}

// --- remote_init ---
extern "C" unsigned char gRemoteCollectionMaskById;

extern "C" {

extern const char kObjectRemoteIdAssertionFormat[];
extern const char kObjectRemoteInvalidIndexAssertionFormat[];

void RemoteInit(GXObject *LevelStruct) {
    if (LevelStruct->gob_work0 < 0) {
        assert_fail(kObjectRemoteInvalidIndexAssertionFormat, LevelStruct->gob_xpos >> 0x10,
                    LevelStruct->gob_ypos >> 0x10, LevelStruct->gob_work0);
        return;
    }
    int RemoteID = LevelStruct->gob_work1;
    if (RemoteID < 0 || 2 < RemoteID) {
        assert_fail(reinterpret_cast<const char *>(kObjectRemoteIdAssertionFormat), LevelStruct->gob_xpos >> 0x10,
                    LevelStruct->gob_ypos >> 0x10, RemoteID);
    } else {
        ((unsigned char *)((char *)&gRemotesGained))[gCurrentLevelIndex] |=
            ((unsigned char *)((char *)&gRemoteCollectionMaskById))[RemoteID];
        RemoteID = GetRemoteStatus(LevelStruct->gob_work0);
        if (RemoteID != 0) {
            GOB_RemoveObject(reinterpret_cast<GXObject *>(LevelStruct));
            if (RemoteID != 2) {
                ((unsigned char *)((char *)&gRemotesGained))[gCurrentLevelIndex] |=
                    ((unsigned char *)((char *)&gRemoteCollectionMaskById))[LevelStruct->gob_work1] << 4;
            }
        }
    }
}
}
