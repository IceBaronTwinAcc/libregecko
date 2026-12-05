#pragma once

#include <stdint.h>

struct ObjectList {
    void *head;
    void *tail;
    void *tailPred;
};

extern "C" {
extern ObjectList free_object_list_head;
extern ObjectList gLevelObjectLists[10];
extern ObjectList gFreeCollisionObjects;
extern ObjectList gCollisionObjects;
extern ObjectList gCollisionObjectsByType[12];
extern void *GOB_ObjectsMem;
}
