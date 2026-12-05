#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"

// --- object_draw_default_frame_callback ---
extern "C" {
extern "C" void object_draw_default_frame_callback(GXObject *object) {
    GOB_DisplayObject(object);
}
}

// --- object_draw_particle_overlay_at_camera_relative_x ---
extern "C" {

extern "C" void object_draw_particle_overlay_at_camera_relative_x(GXObject *object) {
    object->gob_xpos = object->gob_work5 + gCameraXPosition;
    object_draw_particle_overlay_with_emission(object);
}
}

// --- object_draw_scripted_scale_and_fade ---
extern "C" void GFX_Fade(int, int, int, int, int, int, int);
extern "C" int gObjectFadeActionByPhase[4];

extern "C" void object_draw_scripted_scale_and_fade(GXObject *object) {
    int action = gObjectFadeActionByPhase[object->gob_work0];
    if (action > 20) {
        object->gob_xScale = action;
        object->gob_yScale = action;
        object->gob_work0++;
        GOB_DisplayObjectScaleAndRotate(object);
        return;
    }
    switch (action) {
    case 0:
        GFX_Fade(2, 255, 255, 255, 255, 255, 255);
        object->gob_work1 = 5;
        object->gob_work0++;
        GOB_DisplayObjectScaleAndRotate(object);
        break;
    case 1:
        GOB_DisplayObjectScaleAndRotate(object);
        if (--object->gob_work1 == 0) {
            GFX_Fade(15, 0, 255, 0, 255, 0, 255);
            object->gob_work1 = 17;
            object->gob_work0++;
        }
        break;
    case 2:
        if (--object->gob_work1 == 0) {
            gObjectFadeRemovalPending = 0;
            GOB_RemoveObject(object);
        }
        break;
    }
}

// --- object_enable_palette_overlay_for_tree ---
extern "C" {

extern "C" void object_enable_palette_overlay_for_tree(GXObject *object) {
    if (object->sibling())
        object_enable_palette_overlay_for_tree(object->sibling());
    if (object->child())
        object_enable_palette_overlay_for_tree(object->child());
    object_add_parent_chain_position(object);
    object->gob_saved_doit = object->gob_doit;
    object->gob_saved_draw = object->gob_draw;
    object->gob_saved_clid = object->gob_clid;
    object->gob_extra100[3] = static_cast<int32_t>(object->gob_flags);
    object->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
    object->set_draw_fn(&object_draw_with_palette_overlay);
    object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
    CLD_RemoveObjectCollision(object);
}
}

// --- object_enable_palette_overlay_from_root ---
extern "C" {
extern "C" void object_enable_palette_overlay_for_tree(GXObject *);
extern "C" void object_enable_palette_overlay_from_root(GXObject *object) {
    while (GXObject *parent = object->parent()) {
        object = parent;
    }
    object_enable_palette_overlay_for_tree(object);
}
}

// --- object_finish_tile_animation_immediately ---
extern "C" {
extern "C" {
extern int gObjectTileAnimationFinishGuard;
}
extern "C" void directional_tile_pattern_animation_do_it(GXObject *);

extern "C" void object_finish_tile_animation_immediately(GXObject *object) {
    if (gObjectTileAnimationFinishGuard == 0) {
        gObjectTileAnimationFinishGuard = 1;
        int objectFlags = (int)object->gob_flags;
        while ((objectFlags & 0x100000) == 0) {
            directional_tile_pattern_animation_do_it(object);
            objectFlags = (int)object->gob_flags;
        }
        gObjectTileAnimationFinishGuard = 0;
    }
}
}

// --- object_make_position_relative_to_link ---
extern "C" {
void object_make_position_relative_to_link(GXObject *object) {
    GXObject *linkedObject = object->parent();
    if (linkedObject != nullptr) {
        object->gob_xpos = static_cast<int32_t>(static_cast<uint32_t>(object->gob_xpos) -
                                                static_cast<uint32_t>(linkedObject->gob_xpos));
        object->gob_ypos = static_cast<int32_t>(static_cast<uint32_t>(object->gob_ypos) -
                                                static_cast<uint32_t>(linkedObject->gob_ypos));
    }
    return;
}
}

// --- object_movement_setup_noop_hook ---
extern "C" {
extern "C" void object_movement_setup_noop_hook() {}
}

// --- object_remove_after_timed_steps ---
extern "C" {
void object_remove_after_timed_steps(GXObject *object) {
    object->gob_work6 -= 1;
    if (object->gob_work6 <= 0) {
        object->gob_work6 = 3;
        object->gob_currentFrameIndex += 1;
        if (object->gob_currentFrameIndex > 9)
            GOB_RemoveMapObject(reinterpret_cast<GXObject *>(object));
    }
}
}

// --- object_restore_callbacks_from_tree_root ---
extern "C" {
extern "C" void object_restore_linked_tree_callbacks(GXObject *);

extern "C" void object_restore_callbacks_from_tree_root(GXObject *object) {
    while (GXObject *parent = object->parent())
        object = parent;
    object_restore_linked_tree_callbacks(object);
}
}

// --- object_restore_linked_tree_callbacks ---
extern "C" {
void object_make_position_relative_to_link(GXObject *);
void CLD_AddObjectCollision(GXObject *, int *, int *, int *);

extern "C" void object_restore_linked_tree_callbacks(GXObject *linkedObject) {
    if (linkedObject->sibling() != 0)
        object_restore_linked_tree_callbacks(linkedObject->sibling());
    if (linkedObject->child() != 0)
        object_restore_linked_tree_callbacks(linkedObject->child());
    object_make_position_relative_to_link(linkedObject);
    linkedObject->gob_doit = linkedObject->gob_saved_doit;
    linkedObject->gob_draw = linkedObject->gob_saved_draw;
    linkedObject->gob_clid = linkedObject->gob_saved_clid;
    linkedObject->gob_flags = static_cast<uint32_t>(linkedObject->gob_extra100[3]);
    CLD_AddObjectCollision(linkedObject,
                           reinterpret_cast<int *>(static_cast<intptr_t>(linkedObject->gob_collidePriority)),
                           reinterpret_cast<int *>(static_cast<intptr_t>((linkedObject->gob_extra100[3] & 0xf00) >> 8)),
                           static_cast<int *>(linkedObject->gob_checkClid));
}
}

// --- object_setup_movement_mode_two ---
extern "C" {
extern "C" void object_movement_setup_noop_hook();

extern "C" void object_setup_movement_mode_two(char *object) {
    reinterpret_cast<GXObject *>(object)->gob_state = 2;
    object_movement_setup_noop_hook();
}
}

// --- object_step_physics_xy ---
extern "C" {
extern "C" void object_step_physics_xy(void **object) {
    GOB_PhysicsStepX(reinterpret_cast<GXObject *>(object));
    GOB_PhysicsStepY(reinterpret_cast<GXObject *>(object));
}
}
