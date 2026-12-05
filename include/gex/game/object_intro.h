#pragma once

#include <stdint.h>

struct ObjectIntroTracker;
using ObjectIntroCallback = void (*)(unsigned char *, ObjectIntroTracker *);

struct ObjectIntroTracker {
    unsigned char *objects;
    ObjectIntroCallback callback;
    int32_t count, unk0c, unk10;
    int32_t xFirst, xLast, yFirst, yLast, prevX, prevY;
    int32_t width, height, radius, remove_radius;
};

extern "C" {
void OBI_InitializeObjectIntroTracker(ObjectIntroTracker *, ObjectIntroCallback, int, int, int, int, int, int);
ObjectIntroTracker *OBI_NewObjectIntroTracker(unsigned char *, int, ObjectIntroCallback, int, int, int, int, int, int);
void OBI_IntroduceAllImmediate(ObjectIntroTracker *);
void OBI_IntroduceObjects(ObjectIntroTracker *, int, int, int);
void GOB_AddMapObject(unsigned char *, ObjectIntroTracker *);
extern ObjectIntroTracker **M1_ObjectIntroTrackerTable;
}
