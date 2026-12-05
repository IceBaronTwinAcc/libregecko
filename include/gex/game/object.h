#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "gex/game/encounter_scripts.h"
#include "gex/game/object_intro.h"
#include "gex/game/object_storage.h"

struct Glob;
struct GXObject;

using GXInitCallback = void (*)(GXObject *, int);
using GXDoItCallback = void (*)(GXObject *);
using GXDrawCallback = void (*)(GXObject *);
using GXClidCallback = void (*)(GXObject *, void *);
using GXCheckClidCallback = int (*)(GXObject *, GXObject *);

struct GXObjectEvent {
    int32_t eventNumber;
    void *eventToCall;

    void *callback() const {
        return eventToCall;
    }
    void set_callback(const void *fn) {
        eventToCall = const_cast<void *>(fn);
    }
};

struct CollideObject {
    void *next;
    void *prev;
    void *obj;
};

// Canonical native GXObject structure.
// All pointers are real native C++ pointers on both 32-bit and 64-bit targets.
// gob_next and gob_prev stay at slots 0 and 1 so intrusive list routines
// (ObjectList / LST_*) operate directly on GXObject nodes.
struct GXObject {
    // Intrusive list links (ObjectList / LST_*) — must remain first two pointers.
    GXObject *gob_next;
    GXObject *gob_prev;

    // Type & sprite/glob load data
    int32_t gob_type;
    void *gob_loadData;

    // Two native script slots
    EncounterScript gob_scripts[2];

    // Current animation frame
    int32_t gob_currentFrameGroup;
    int32_t gob_currentFrameIndex;

    // Object lifecycle callbacks
    void *gob_init;
    void *gob_doit;
    void *gob_draw;
    void *gob_clid;

    // Saved callbacks used by freeze/restore routines (004330c0 / 00432c90 / 00422790)
    void *gob_saved_doit;
    void *gob_saved_draw;
    void *gob_saved_clid;

    // Core flags & state (script field 0)
    int32_t gob_misc68;
    uint32_t gob_flags;
    int32_t gob_state;
    int32_t gob_newState;

    // Position & kinematics (16.16 fixed point)
    int32_t gob_xpos;
    int32_t gob_ypos;
    int32_t gob_xVel;
    int32_t gob_maxxVel;
    int32_t gob_xAccl;
    int32_t gob_yVel;
    int32_t gob_maxyVel;
    int32_t gob_yAccl;

    // Per-object work registers (work0..work7; pointer-bearing uses go through
    // work_ptr/set_work_ptr or field_ptr/set_field_ptr)
    int32_t gob_work0;
    int32_t gob_work1;
    int32_t gob_work2;
    int32_t gob_work3;
    int32_t gob_work4;
    int32_t gob_work5;
    int32_t gob_work6;
    int32_t gob_work7;

    // Rendering & scale
    int32_t gob_flashTime;
    uint32_t gob_rect;
    void *gob_plut;
    int32_t gob_angle;
    int32_t gob_xScale;
    int32_t gob_yScale;
    int32_t gob_removeRadius;

    // Previous-frame state & contour/edge bounds
    int32_t gob_xold;
    int32_t gob_yold;
    int32_t gob_oldContourDist;
    uint32_t gob_flags2;
    int32_t gob_leftEdge;
    int32_t gob_rightEdge;
    int32_t gob_topEdge;
    int32_t gob_bottomEdge;
    int32_t gob_oldGroup;
    int32_t gob_oldIndex;
    uint32_t gob_oldFlags;

    // Extra per-object state (f110 = rider/platform, f114 = counter/sentinel)
    int32_t gob_extra100[4];
    int32_t gob_f110;
    int32_t gob_f114;
    int32_t gob_extra118[17];

    // Hierarchy & collision links
    GXObject *gob_parent;
    GXObject *gob_child;
    GXObject *gob_sibling;
    int32_t gob_collidePriority;
    void *gob_checkClid;
    int32_t *gob_hitBox;
    int32_t *gob_hitOtherBox;
    GXObject *gob_hitObject;
    int32_t gob_unk17c;

    // Collision/intro links
    int32_t gob_extra180[3];
    int32_t *gob_intro;
    ObjectIntroTracker *gob_introTracker;

    // 12 event slots
    GXObjectEvent gob_events[12];

    // Motion-blur / frame-history tail
    int32_t gob_lastDrawFrame;
    int32_t gob_lastDrawX;
    int32_t gob_lastDrawY;
    int32_t gob_tail200;
    int32_t gob_tail204;

    // Native pointer backing for dual-use scalar/pointer script fields
    // (indexed by scalar_field_ptr field_index: 0x00..0x48).
    // Reading checks *scalar_field_ptr(idx) != 0 so zeroing the scalar slot
    // (e.g. gob_f110 = 0 or memset) automatically clears the pointer.
    static constexpr int kFieldPtrCount = 0x49;
    void *gob_field_ptrs[kFieldPtrCount];

    // Typed pointer accessors
    GXObject *next() const {
        return gob_next;
    }
    void set_next(GXObject *p) {
        gob_next = p;
    }
    GXObject *prev() const {
        return gob_prev;
    }
    void set_prev(GXObject *p) {
        gob_prev = p;
    }

    void *load_data() const {
        return gob_loadData;
    }
    void set_load_data(const void *p) {
        gob_loadData = const_cast<void *>(p);
    }

    template <typename F = GXInitCallback> F init_fn() const {
        return reinterpret_cast<F>(gob_init);
    }
    template <typename F> void set_init_fn(F fn) {
        gob_init = reinterpret_cast<void *>(fn);
    }

    template <typename F = GXDoItCallback> F doit_fn() const {
        return reinterpret_cast<F>(gob_doit);
    }
    template <typename F> void set_doit_fn(F fn) {
        gob_doit = reinterpret_cast<void *>(fn);
    }

    template <typename F = GXDrawCallback> F draw_fn() const {
        return reinterpret_cast<F>(gob_draw);
    }
    template <typename F> void set_draw_fn(F fn) {
        gob_draw = reinterpret_cast<void *>(fn);
    }

    template <typename F = GXClidCallback> F clid_fn() const {
        return reinterpret_cast<F>(gob_clid);
    }
    template <typename F> void set_clid_fn(F fn) {
        gob_clid = reinterpret_cast<void *>(fn);
    }

    template <typename F = GXCheckClidCallback> F check_clid_fn() const {
        return reinterpret_cast<F>(gob_checkClid);
    }
    template <typename F> void set_check_clid_fn(F fn) {
        gob_checkClid = reinterpret_cast<void *>(fn);
    }

    void *plut() const {
        return gob_plut;
    }
    void set_plut(const void *p) {
        gob_plut = const_cast<void *>(p);
    }

    GXObject *parent() const {
        return gob_parent;
    }
    void set_parent(GXObject *p) {
        gob_parent = p;
    }
    GXObject *child() const {
        return gob_child;
    }
    void set_child(GXObject *p) {
        gob_child = p;
    }
    GXObject *sibling() const {
        return gob_sibling;
    }
    void set_sibling(GXObject *p) {
        gob_sibling = p;
    }

    int32_t *hit_box() const {
        return gob_hitBox;
    }
    void set_hit_box(int32_t *p) {
        gob_hitBox = p;
    }
    int32_t *hit_other_box() const {
        return gob_hitOtherBox;
    }
    void set_hit_other_box(int32_t *p) {
        gob_hitOtherBox = p;
    }
    GXObject *hit_object() const {
        return gob_hitObject;
    }
    void set_hit_object(GXObject *p) {
        gob_hitObject = p;
    }

    int32_t *intro() const {
        return gob_intro;
    }
    void set_intro(const void *p) {
        gob_intro = static_cast<int32_t *>(const_cast<void *>(p));
    }
    ObjectIntroTracker *intro_tracker() const {
        return gob_introTracker;
    }
    void set_intro_tracker(ObjectIntroTracker *p) {
        gob_introTracker = p;
    }

    void *script_ptr(unsigned slot) const {
        return gob_scripts[slot].script;
    }
    void set_script_ptr(unsigned slot, const void *p) {
        gob_scripts[slot].script = static_cast<unsigned char *>(const_cast<void *>(p));
    }

    // Dynamic script/property scalar field access (field_index 0 == gob_misc68).
    int32_t *scalar_field_ptr(int field_index) {
        switch (field_index) {
        case 0x00:
            return &gob_misc68;
        case 0x01:
            return reinterpret_cast<int32_t *>(&gob_flags);
        case 0x02:
            return &gob_state;
        case 0x03:
            return &gob_newState;
        case 0x04:
            return &gob_xpos;
        case 0x05:
            return &gob_ypos;
        case 0x06:
            return &gob_xVel;
        case 0x07:
            return &gob_maxxVel;
        case 0x08:
            return &gob_xAccl;
        case 0x09:
            return &gob_yVel;
        case 0x0a:
            return &gob_maxyVel;
        case 0x0b:
            return &gob_yAccl;
        case 0x0c:
            return &gob_work0;
        case 0x0d:
            return &gob_work1;
        case 0x0e:
            return &gob_work2;
        case 0x0f:
            return &gob_work3;
        case 0x10:
            return &gob_work4;
        case 0x11:
            return &gob_work5;
        case 0x12:
            return &gob_work6;
        case 0x13:
            return &gob_work7;
        case 0x14:
            return &gob_flashTime;
        case 0x15:
            return reinterpret_cast<int32_t *>(&gob_rect);
        case 0x17:
            return &gob_angle;
        case 0x18:
            return &gob_xScale;
        case 0x19:
            return &gob_yScale;
        case 0x1a:
            return &gob_removeRadius;
        case 0x1b:
            return &gob_xold;
        case 0x1c:
            return &gob_yold;
        case 0x1d:
            return &gob_oldContourDist;
        case 0x1e:
            return reinterpret_cast<int32_t *>(&gob_flags2);
        case 0x1f:
            return &gob_leftEdge;
        case 0x20:
            return &gob_rightEdge;
        case 0x21:
            return &gob_topEdge;
        case 0x22:
            return &gob_bottomEdge;
        case 0x23:
            return &gob_oldGroup;
        case 0x24:
            return &gob_oldIndex;
        case 0x25:
            return reinterpret_cast<int32_t *>(&gob_oldFlags);
        case 0x26:
            return &gob_extra100[0];
        case 0x27:
            return &gob_extra100[1];
        case 0x28:
            return &gob_extra100[2];
        case 0x29:
            return &gob_extra100[3];
        case 0x2a:
            return &gob_f110;
        case 0x2b:
            return &gob_f114;
        default:
            if (field_index >= 0x2c && field_index < 0x2c + 17)
                return &gob_extra118[field_index - 0x2c];
            if (field_index == 0x40)
                return &gob_collidePriority;
            if (field_index == 0x45)
                return &gob_unk17c;
            if (field_index >= 0x46 && field_index < 0x49)
                return &gob_extra180[field_index - 0x46];
            return nullptr;
        }
    }

    const int32_t *scalar_field_ptr(int field_index) const {
        return const_cast<GXObject *>(this)->scalar_field_ptr(field_index);
    }

    template <typename T = void> T *field_ptr(int field_index) const {
        if (field_index < 0 || field_index >= kFieldPtrCount)
            return nullptr;
        const int32_t *scalar = scalar_field_ptr(field_index);
        if (scalar && *scalar == 0)
            return nullptr;
        return static_cast<T *>(gob_field_ptrs[field_index]);
    }

    void set_field_ptr(int field_index, const void *p) {
        if (field_index < 0 || field_index >= kFieldPtrCount)
            return;
        gob_field_ptrs[field_index] = const_cast<void *>(p);
        if (int32_t *scalar = scalar_field_ptr(field_index))
            *scalar = (p != nullptr) ? 1 : 0;
    }

    template <typename T = void> T *work_ptr_slot(int work_index) const {
        return field_ptr<T>(0x0c + work_index);
    }
    void set_work_ptr_slot(int work_index, const void *p) {
        set_field_ptr(0x0c + work_index, p);
    }

    const uint8_t *path_start() const {
        return work_ptr_slot<const uint8_t>(3);
    }
    void set_path_start(const uint8_t *p) {
        set_work_ptr_slot(3, p);
    }
    const uint8_t *path_cursor() const {
        return work_ptr_slot<const uint8_t>(4);
    }
    void set_path_cursor(const uint8_t *p) {
        set_work_ptr_slot(4, p);
    }

    GXObject *rider() const {
        return field_ptr<GXObject>(0x2a);
    }
    void set_rider(GXObject *p) {
        set_field_ptr(0x2a, p);
    }

    template <typename T = void> T *collide_node() const {
        return field_ptr<T>(0x46);
    }
    void set_collide_node(const void *p) {
        set_field_ptr(0x46, p);
    }

    template <typename T = void> T *maxx_vel_ptr() const {
        return field_ptr<T>(0x07);
    }
    void set_maxx_vel_ptr(const void *p) {
        set_field_ptr(0x07, p);
    }

    template <typename T = void> T *flash_time_ptr() const {
        return field_ptr<T>(0x14);
    }
    void set_flash_time_ptr(const void *p) {
        set_field_ptr(0x14, p);
    }
};

static_assert(offsetof(GXObject, gob_next) == 0, "GXObject intrusive list next link");
static_assert(offsetof(GXObject, gob_prev) == sizeof(void *), "GXObject intrusive list prev link");
