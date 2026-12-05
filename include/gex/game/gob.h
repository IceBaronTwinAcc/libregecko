#pragma once

#include "gex/game/globals.h"
#include "gex/game/object.h"

extern "C" {
void GOB_ResetState(GXObject *gob);
void GOB_DisplayObject(GXObject *gob);
void GOB_PutObjectInfrontOfObject(GXObject *front, GXObject *back);
void GOB_RemoveObject(GXObject *gob);
GXObject *GOB_AddObject(int x, int y, int id, void *extra);
int OBI_CheckRemoveObject(GXObject *gob);
}
