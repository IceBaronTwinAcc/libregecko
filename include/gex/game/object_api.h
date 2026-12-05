#pragma once

#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/object.h"
#include "gex/game/object_definitions.h"

struct GXObFrame;

extern "C" {
extern void *gBossDiveObjectSlots[8];
extern int *gObject258TrackedEffectObjects[6];
extern void *gObject307FadeController;
extern void *gObject315Head;
extern void *gObjectBossPointer;
extern volatile int gObjectIntroTrackerCount;
extern void *gObjectOb258Pointer;
extern void *gObjectOb258PointerSlot2;
extern void *gObjectOb259Pointer;
extern void *gObjectTurtlePointer;
extern void *gTileAnimationObjects[4];
void CollectAnItem(unsigned int value);
void CollectibleReset(void);
void DefDoIt(GXObject *object);
void DefDraw(GXObject *object);
void DefHit(GXObject *gob, int *hit);
void DefInit(GXObject *argument_0, int argument_1);
void EFECT_AddPuff(int x, int y, unsigned int flags, int angle, unsigned int priority);
void EnemyInitPath(GXObject *object);
void GOB_DisplayObjectScaleAndRotate(GXObject *displayObject);
int GOB_GetHotSpot(GXObject *gob, int hotspotSet, int hotspotIndex, int *outX, int *outY);
GXObFrame *GOB_GetCurrentFrame(GXObject *gob);
GXObFrame *GOB_GetCurrentFrameWithDefault(GXObject *gob);
GXObFrame *GOB_GetOldFrame(GXObject *gob);
void GOB_KeepOutOfTiles(GXObject *gob);
void GOB_PhysicsStepX(GXObject *object);
void GOB_PhysicsStepY(GXObject *object);
void GOB_ProcessEvents(GXObject *object);
void GOB_PutObjectBehindObject(void *object, void *referenceObject);
void GOB_Remove(GXObject *object);
void GOB_RemoveMapObject(GXObject *object);
void GOB_RezzifyObject(GXObject *object);
void GOB_SetObjectDisplayPriority(GXObject *object, unsigned int displayPriority);
void OBT_FreeObjectTextureMaps();
void OIN_SetIntroDistance(unsigned int introDistance);
void effect_spawn_particle_for_object_229_or_234(GXObject *parent, int mode);
void object_94_install_flickering_overlay_for_tree(GXObject *object);
void object_add_parent_chain_position(GXObject *object);
void object_advance_motion_path(GXObject *object);
void object_apply_depth_scale_and_draw_offset(GXObject *object);
void object_draw_default_frame_callback(GXObject *object);
void object_draw_particle_overlay_with_emission(GXObject *object);
void object_draw_scripted_scale_and_fade(GXObject *object);
void object_draw_with_palette_overlay(GXObject *object);
void object_enable_palette_overlay_from_root(GXObject *object);
void object_setup_movement_mode_two(char *object);
void object_step_physics_xy(void **object);
}
