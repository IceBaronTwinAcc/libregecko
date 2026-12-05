#pragma once

namespace gex {
struct LevelState;
}

struct GXObject;

extern "C" {
extern gex::LevelState *gBlockAnims;
unsigned int M1_GetBlockAttributeIDAtPos(const gex::LevelState *level, int x, int y);
unsigned int GetGlueDist(void *collisionData, GXObject *object);
}
