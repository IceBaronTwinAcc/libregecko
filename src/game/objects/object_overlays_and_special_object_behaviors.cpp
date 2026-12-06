#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/parallax.h"
#include "gex/engine/quarter_sine.h"
#include "gex/game/collision.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/palette_source.h"
#include "gex/engine/render_api.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/collision_api.h"
#include "gex/game/level_api.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"
#include "gex/game/ui_api.h"
#include "gex/engine/script_api.h"

// --- object_329_update_stub ---
extern "C" {
extern "C" void object_329_update_stub() {}
}

// --- object_369_noop_hook ---
extern "C" {
extern "C" void object_369_noop_hook(GXObject *) {}
}

// --- object_370_init ---
extern "C" {
extern void VFX_Reset(void);
void object_370_init(GXObject *gob)

{
    if (gob->gob_work0 != 0) {
        VSIT_PlayVoiceSituation(gob->gob_work0);
    }
    if (gob->gob_work1 != 0) {
        VSIT_ForceVoiceSituation(gob->gob_work1);
    }
    if (gob->gob_work2 != 0) {
        VFX_Reset();
    }
    if (gob->gob_work3 != 0) {
        VSIT_UnforceVoiceSituation();
    }
    return;
}
}

// --- object_372_init ---
extern "C" {
unsigned object_372_init(GXObject *object) {
    gLevelObjectIntroRadius = object->gob_work0;
    OIN_SetIntroDistance(static_cast<unsigned>(object->gob_work0));
    GOB_RemoveMapObject(reinterpret_cast<GXObject *>(object));
    return 0;
}
}

// --- object_387_draw ---
extern "C" {
extern "C" void object_387_draw(GXObject *gob) {
    if (gob->gob_currentFrameGroup == 0xd) {
        gob->gob_lastDrawX = gob->gob_xpos;
        gob->gob_lastDrawY = gob->gob_ypos;
    }
    DefDraw(gob);
}
}

// --- object_3_init ---
extern "C" {
extern "C" void object_3_init(void *object) {
    EnemyInitPath(reinterpret_cast<GXObject *>(object));
}
}

// --- object_4_init ---
extern "C" {

extern char kStrLevelMapManyParallaxsOneLevel[];
void object_4_init(GXObject *gob, int loaded) {
    if (loaded)
        return;
    GOB_SetObjectDisplayPriority(reinterpret_cast<GXObject *>(gob), gob->gob_work1);
    gob->gob_work2 = 0;
    unsigned free_slot = gex::parallax_capacity;
    for (unsigned i = 0; i < gex::parallax_capacity; ++i) {
        const auto &archive = gex::parallax_archives[i];
        if (archive.sectors && archive.index == gob->gob_work0) {
            gob->gob_work2 = i + 1;
            return;
        }
        if (!archive.sectors)
            free_slot = i;
    }
    if (free_slot == gex::parallax_capacity) {
        assert_fail(reinterpret_cast<const char *>(kStrLevelMapManyParallaxsOneLevel));
        return;
    }
    auto &archive = gex::parallax_archives[free_slot];
    PAR_LoadParallaxs(gob->gob_work0, &archive);
    if (archive.sectors)
        gob->gob_work2 = free_slot + 1;
}
}

// --- object_5_init_stub ---
extern "C" {
void object_5_init_stub(void)

{
    return;
}
}

// --- object_93_emit_directional_sparks ---
extern "C" {

int abs(int);

#define SINE_QUADRANT(b)                                                                                               \
    ((b) > 128 ? -(((b) - 128) > 64 ? gex::quarter_sine(256, -(b)) : gex::quarter_sine(-128, (b)))                     \
               : ((b) > 64 ? gex::quarter_sine(128, -(b)) : gex::quarter_sine(0, (b))))
#define COS_ANGLE (sparkAngle + 64)
void object_93_emit_directional_sparks(GXObject *gob, int big) {
    int sparkIndex;
    int baseDirection;
    int inheritedSpeed;
    GXObject *sparkObject;
    int sparkAngle;
    int sparkSpeed;
    baseDirection = ((((gob->gob_flags & 0x80000000 ? 4 : 0) + 2) << 5) + (gob->gob_angle >> 16 & ~0x1f)) & 0xe0;
    inheritedSpeed = (abs(gob->gob_yVel) + abs(gob->gob_xVel)) >> 8;
    for (sparkIndex = 6; sparkIndex; sparkIndex--) {
        sparkObject = GOB_AddObject(0x5c, gob->gob_xpos, gob->gob_ypos, gScriptCurrentGlob);
        if (sparkObject) {
            sparkAngle = ((UTL_ReallyRandom32() & 0x3f) + baseDirection - 0x20) & 0xff;
            sparkSpeed = (UTL_ReallyRandom(4) << 16 >> 8) + inheritedSpeed;
            sparkObject->gob_flags |= 0xc000;
            sparkObject->gob_maxxVel = 0x7fff0000;
            sparkObject->gob_xVel =
                ((sparkAngle < 0
                      ? -(-sparkAngle > 256 ? SINE_QUADRANT((-sparkAngle) % 256) : SINE_QUADRANT(-sparkAngle))
                      : (sparkAngle > 256 ? SINE_QUADRANT(sparkAngle % 256) : SINE_QUADRANT(sparkAngle))) >>
                 8) *
                    sparkSpeed >>
                2;
            sparkObject->gob_maxyVel = 0x7fff0000;
            sparkObject->gob_yVel =
                -(((COS_ANGLE < 0
                        ? -(-COS_ANGLE > 256
                                ? SINE_QUADRANT((-COS_ANGLE) % 256)
                                : (-COS_ANGLE > 128 ? -((-COS_ANGLE - 128) > 64 ? gex::quarter_sine(320, sparkAngle)
                                                                                : gex::quarter_sine(-192, -sparkAngle))
                                                    : (-COS_ANGLE > 64 ? gex::quarter_sine(192, sparkAngle)
                                                                       : gex::quarter_sine(-64, -sparkAngle))))
                        : (COS_ANGLE > 256
                               ? SINE_QUADRANT(COS_ANGLE % 256)
                               : (COS_ANGLE > 128 ? -((COS_ANGLE - 128) > 64 ? gex::quarter_sine(192, -sparkAngle)
                                                                             : gex::quarter_sine(-64, sparkAngle))
                                                  : (COS_ANGLE > 64 ? gex::quarter_sine(64, -sparkAngle)
                                                                    : gex::quarter_sine(64, sparkAngle))))) >>
                   8) *
                  sparkSpeed) >>
                2;
            sparkObject->gob_yAccl = 0x4000;
            sparkObject->gob_currentFrameGroup = big ? 0x20 : 0x1b;
            sparkObject->gob_work0 = 6;
            sparkObject->gob_state = 0x36;
            sparkObject->gob_xScale = 0x20000;
            sparkObject->gob_work4 = -0x4000;
            sparkObject->gob_yScale = 0x20000;
            sparkObject->gob_work6 = -0x4000;
            GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(sparkObject), reinterpret_cast<GXObject *>(gob));
        }
    }
}
}

// --- object_93_install_particle_overlay_for_tree ---
extern "C" {
void object_93_install_particle_overlay_for_tree(GXObject *object, int direction) {
    if (object->sibling())
        object_93_install_particle_overlay_for_tree(object->sibling(), direction);
    if (object->child())
        object_93_install_particle_overlay_for_tree(object->child(), direction);
    object_add_parent_chain_position(object);
    object->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
    object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
    object->gob_work0 = direction;
    object->gob_work1 = 0;
    object->set_draw_fn(&object_draw_particle_overlay_with_emission);
    object->gob_work2 = 0;
    const int32_t *currentFrame =
        static_cast<const int32_t *>(static_cast<const void *>(GOB_GetCurrentFrameWithDefault(object)));
    if (currentFrame != nullptr) {
        int left, right, top, bottom;
        right = object->gob_flags & 0x80000000;
        bottom = object->gob_flags & 0x40000000;
        left = right ? -(int)currentFrame[2] : (int)currentFrame[0];
        right = right ? -(int)currentFrame[0] : (int)currentFrame[2];
        top = bottom ? -(int)currentFrame[3] : (int)currentFrame[1];
        bottom = bottom ? -(int)currentFrame[1] : (int)currentFrame[3];
        right = (right - left + 1) >> 1;
        bottom = (bottom - top + 1) >> 1;
        object->gob_work4 = left + right;
        object->gob_work5 = top + bottom;
        object->gob_work6 = right;
        object->gob_work7 = bottom;
    } else {
        object->gob_work4 = 0;
        object->gob_work5 = 0;
        object->gob_work6 = 0;
        object->gob_work7 = 0;
    }
    CLD_RemoveObjectCollision(object);
}
}

// --- object_94_draw_flickering_overlay ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void GOB_ResetPos(GXObject *gob);
void object_94_draw_flickering_overlay(GXObject *gob) {
    GXObject overlay{};
    if (gob->gob_work1 < 0) {
        gob->gob_work1 = UTL_ReallyRandom(4);
        gob->gob_work0 = !gob->gob_work0;
    } else
        gob->gob_work1--;
    overlay.gob_xpos = gob->gob_work4 + gob->gob_xpos;
    overlay.gob_ypos = gob->gob_ypos + gob->gob_work5;
    overlay.gob_currentFrameIndex = 0;
    overlay.gob_currentFrameGroup = 0x1e;
    overlay.set_load_data(gScriptCurrentGlob);
    overlay.gob_xScale = 0x10000;
    overlay.gob_flags = 0;
    overlay.gob_rect = 0x1f801f00;
    overlay.gob_angle = 0;
    overlay.gob_yScale = 0x10000;
    if (gob->gob_work0)
        overlay.set_plut(gObject94OverlayPaletteA);
    else
        overlay.set_plut(gObject94OverlayPaletteB);
    GOB_DisplayObject(reinterpret_cast<GXObject *>(&overlay));
    if (!(gob->gob_work2 & 3))
        gob->set_plut(nullptr);
    else {
        gob->set_plut(gObject94OverlayPaletteB);
        if (!gob->gob_work0)
            gob->set_plut(gObject94OverlayPaletteA);
    }
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    if (--gob->gob_work2 <= 0) {
        GOB_ResetPos(gob);
        RezOutAll(gob);
    }
}
}

// --- object_94_install_flickering_overlay_for_tree ---
extern "C" {
extern "C" void object_94_draw_flickering_overlay(GXObject *);

extern "C" void object_94_install_flickering_overlay_for_tree(GXObject *object) {
    if (object->sibling() != 0)
        object_94_install_flickering_overlay_for_tree(object->sibling());
    if (object->child() != 0)
        object_94_install_flickering_overlay_for_tree(object->child());
    object_add_parent_chain_position(object);
    object->set_doit_fn(static_cast<GXDoItCallback>(nullptr));
    object->set_clid_fn(static_cast<GXClidCallback>(nullptr));
    object->gob_flags &= 0xffbfffffu;
    object->gob_work0 = 0;
    object->set_draw_fn(&object_94_draw_flickering_overlay);
    object->gob_work2 = 0x1e;
    object->gob_work1 = 0;
    CLD_RemoveObjectCollision(object);
    const int32_t *currentFrame =
        static_cast<const int32_t *>(static_cast<const void *>(GOB_GetCurrentFrameWithDefault(object)));
    object->gob_work4 = 0;
    if (currentFrame != nullptr) {
        unsigned int f = object->gob_flags & 0x40000000;
        int a;
        int b;
        if (f)
            a = -(int)currentFrame[3];
        else
            a = (int)currentFrame[1];
        if (f)
            b = -(int)currentFrame[1];
        else
            b = (int)currentFrame[3];
        object->gob_work5 = static_cast<int32_t>((a + ((b - a + 1) >> 1)));
    } else {
        object->gob_work5 = 0;
    }
}
}

// --- object_95_handle_overlay_platform_contact ---
extern "C" {

void object_95_remove_triggered_overlay(GXObject *object);
void object_95_handle_overlay_platform_contact(GXObject *object, CollisionEvent *collisionData) {
    AngleEdges edgeData;
    int edgeResult;

    if (collisionData->code == 0) {
        return;
    }

    if ((static_cast<uint32_t>(*object->hit_other_box()) & 0xffff) == 1) {
        object_95_remove_triggered_overlay(object);
        return;
    }

    if (gPlayerObject == object->hit_object()) {
        edgeResult = CLD_ComputeAngleEdges(object->hit_object(), &edgeData);
        if (edgeResult != 0) {
            if (((GetTileFlagsAtPosition(edgeData.left, edgeData.top) & 0x80000000) != 0) ||
                ((GetTileFlagsAtPosition(edgeData.right, edgeData.top) & 0x80000000) != 0) ||
                ((GetTileFlagsAtPosition(((edgeData.right - edgeData.left) >> 1) + edgeData.left, edgeData.top) &
                  0x80000000) != 0)) {
                object_95_remove_triggered_overlay(object);
                return;
            }
        }
    }

    CLID_GenericPlat(reinterpret_cast<GXObject *>(object), reinterpret_cast<CollisionEvent *>(collisionData));
}
}

// --- object_95_remove_triggered_overlay ---
extern "C" {
void effect_spawn_object_removal_particle_burst(GXObject *);
void GOB_ResetPos(GXObject *);

extern "C" void object_95_remove_triggered_overlay(GXObject *overlayObject) {
    if ((overlayObject->gob_flags & 0x100000) == 0) {
        GXObject *attachedObject = overlayObject->work_ptr_slot<GXObject>(2);
        snd_play_object_sound_default(reinterpret_cast<void **>(overlayObject), 0x7d);
        effect_spawn_object_removal_particle_burst(overlayObject);
        AddVisualScoreFromTable(reinterpret_cast<void **>(attachedObject), 0, 0);
        GOB_ResetPos(attachedObject);
        RezOutAll(attachedObject);
        GOB_RemoveObject(overlayObject);
    }
}
}

// --- object_95_tick_timed_overlay_removal ---
extern "C" {
void effect_spawn_object_removal_particle_burst(GXObject *gob);
void object_restore_callbacks_from_tree_root(GXObject *gob);

void object_95_tick_timed_overlay_removal(GXObject *gob) {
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
    if (gob->gob_work0) {
        if (--gob->gob_work0 < 20) {
            gob->work_ptr_slot<GXObject>(2)->gob_xpos += (gob->gob_work0 & 1) ? 0x10000 : -0x10000;
            if (gob->gob_work1) {
                gob->gob_work1 = 0;
                snd_play_object_sound_default(reinterpret_cast<void **>(gob), 0x7e);
            }
        }
    } else {
        snd_play_object_sound_default(reinterpret_cast<void **>(gob), 0x7d);
        effect_spawn_object_removal_particle_burst(gob);
        object_restore_callbacks_from_tree_root(gob->work_ptr_slot<GXObject>(2));
        GOB_RemoveObject(gob);
    }
    if (gob->gob_f114 == -1)
        gob->gob_f110 = 0;
    gob->gob_f114 = -1;
}
}

// --- object_add_parent_chain_position ---
// VC4 orders commutative operands/registers by internal symbol numbering,

extern "C" {
void object_add_parent_chain_position(GXObject *object) {
    GXObject *parent;
    int dx;
    int dy;
    int x;
    int y;
    dx = 0;
    parent = object->parent();
    if (parent) {
        dy = 0;
        x = object->gob_xpos;
        y = object->gob_ypos;
        while (parent->parent()) {
            dx += parent->gob_xpos;
            dy += parent->gob_ypos;
            parent = parent->parent();
        }
        object->gob_xpos = x + parent->gob_xpos + dx;
        object->gob_lastDrawX = object->gob_xpos;
        object->gob_ypos = y + parent->gob_ypos + dy;
        object->gob_lastDrawY = object->gob_ypos;
    }
}
}

// --- object_apply_depth_scale ---

extern "C" int abs(int);

extern "C" void object_apply_depth_scale(GXObject *object) {
    int depth;
    int depthScale;

    if (object->gob_type == 1)
        depth = gObject233CameraDepthScale;
    else
        depth = object->gob_work2 + gObject233CameraDepthScale;

    if (abs(depth) < 16)
        depthScale = 0x10000000;
    else
        depthScale = 0x10000000 / (depth >> 4);

    depthScale >>= 8;
    object->gob_xScale = (object->gob_xScale >> 8) * depthScale;
    object->gob_yScale = (object->gob_yScale >> 8) * depthScale;
    object->gob_xpos = ((object->gob_xpos - gCameraDepthScaleOriginX) >> 8) * depthScale + gCameraDepthScaleOriginX;
    object->gob_ypos = ((object->gob_ypos - gCameraDepthScaleOriginY) >> 8) * depthScale + gCameraDepthScaleOriginY;
    object->gob_lastDrawX =
        ((object->gob_lastDrawX - gCameraDepthScaleOriginX) >> 8) * depthScale + gCameraDepthScaleOriginX;
    object->gob_lastDrawY =
        ((object->gob_lastDrawY - gCameraDepthScaleOriginY) >> 8) * depthScale + gCameraDepthScaleOriginY;
}

// --- object_apply_depth_scale_and_draw_offset ---
extern "C" void object_apply_depth_scale(GXObject *);

extern "C" void object_apply_depth_scale_and_draw_offset(GXObject *object) {
    object_apply_depth_scale(object);
    object->gob_xpos = static_cast<int32_t>(((int)object->gob_xpos + gCameraWorldOffsetX));
    object->gob_ypos = static_cast<int32_t>(((int)object->gob_ypos + gCameraWorldOffsetY));
    object->gob_lastDrawX = static_cast<int32_t>(((int)object->gob_lastDrawX + gCameraWorldOffsetX));
    object->gob_lastDrawY = static_cast<int32_t>(((int)object->gob_lastDrawY + gCameraWorldOffsetY));
}
