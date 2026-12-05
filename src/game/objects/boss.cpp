#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/graphics_storage.h"

#include "gex/game/globals.h"
#include "gex/game/object_api.h"
#include "gex/game/player_api.h"

// --- boss_apply_player_contact_damage ---

extern "C" void boss_apply_player_contact_damage(GXObject *gob, int *param2) {
    if (*param2 != 0) {
        GXObject *hit = gob->hit_object();
        if (((hit->gob_flags >> 8) & 0xf) == 2) {
            if (gDebugVar > 1) {
                TracePrintf_Debug(reinterpret_cast<const char *>(kStrObjectRuntimeDamageGex));
            }
            PlayerDamage();
        }
    }
}

// --- boss_draw_cycling_red_palette_overlay ---
extern "C" {
extern int gObjectBossDefeatState;
extern int gObjectBossCurrentPhase;

void boss_draw_cycling_red_palette_overlay(GXObject *gob) {
    unsigned short colors[31] = {0x801f, 0x801d, 0x801b, 0x8019, 0x8017, 0x8015, 0x8013, 0x8011, 0x800f, 0x800d, 0x800b,
                                 0x8009, 0x8007, 0x8005, 0x8003, 0x8001, 0x8003, 0x8005, 0x8007, 0x8009, 0x800b, 0x800d,
                                 0x800f, 0x8011, 0x8013, 0x8015, 0x8017, 0x8019, 0x801b, 0x801d, 0xffff};
    void *plut;
    int x;
    int y;
    uint32_t rect;
    unsigned int color;
    x = gob->gob_xpos;
    y = gob->gob_ypos;
    plut = gob->plut();
    rect = gob->gob_rect;
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    color = colors[gObjectBossDefeatState];
    if (color == 0xffff) {
        gObjectBossDefeatState = 0;
        color = 0x801f;
    }
    gex::bossRedPalette.reset(false);
    for (auto &entry : gex::bossRedPalette.colors)
        entry = static_cast<unsigned short>(color);
    gex::bossRedPalette.colors[0] = 0;
    gob->set_plut(gex::bossRedPalette.colors);
    if (--gObjectBossCurrentPhase <= 0) {
        gObjectBossCurrentPhase = 3;
        gObjectBossDefeatState++;
    }
    gob->gob_rect = 0x1f801f80;
    GOB_DisplayObjectScaleAndRotate(reinterpret_cast<GXObject *>(gob));
    gob->gob_xpos = x;
    gob->gob_ypos = y;
    gob->set_plut(plut);
    gob->gob_rect = rect;
}
}

// --- boss_update_turtle_head_attack ---
extern "C" {
int crt_print_formatted_stdout(const char *, ...);
extern char gObjectBossDebugMessage[];
extern void *gBossTrackedObjects[10];

void turtle_boss_choose_attack_from_player_offset(GXObject *);
void KFBossDraw(GXObject *);

void turtle_boss_extend_head_along_attack_curve(GXObject *);
int turtle_boss_move_head_toward_target_along_curve(GXObject *);
void boss_apply_player_contact_damage(GXObject *, int *);
int kf_boss_state(GXObject *gob) {
    int x, y, i;
    int result;
    GXObject *o;
    void **p;
    GXObject *bossObject;
    gObjectTurtlePointer = gob;
    switch (gTurtleBossAttackPhase) {
    case 0:
        turtle_boss_choose_attack_from_player_offset(gob);
        if ((result = GOB_GetHotSpot(reinterpret_cast<GXObject *>(gob), 0, 0, &x, &y))) {
            o = GOB_AddObject(0xe4, x, y, gob->load_data());
            result = (o != nullptr);
            if (o) {
                gObjectBossPointer = o;
                o->gob_currentFrameGroup = 12;
                o->gob_currentFrameIndex = 0;
                o->gob_flags = gob->gob_flags;
                o->gob_xpos = gob->gob_xpos + x;
                o->gob_ypos = gob->gob_ypos + y;
                o->set_doit_fn(static_cast<void (*)(GXObject *)>(nullptr));
                o->set_clid_fn(boss_apply_player_contact_damage);
                o->set_draw_fn(KFBossDraw);
                o->gob_xScale = gob->gob_xScale;
                o->gob_yScale = gob->gob_yScale;
                GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(o),
                                             reinterpret_cast<GXObject *>(gObjectTurtlePointer));
                result = 1;
            }
            for (i = 0; i < 10; i++) {
                o = GOB_AddObject(0xe4, x, y, gob->load_data());
                result = (o != nullptr);
                if (o) {
                    o->gob_currentFrameGroup = 13;
                    o->gob_currentFrameIndex = 0;
                    o->gob_flags = gob->gob_flags;
                    o->gob_xpos = gob->gob_xpos + x;
                    o->gob_ypos = gob->gob_ypos + y;
                    o->set_doit_fn(static_cast<void (*)(GXObject *)>(nullptr));
                    o->set_clid_fn(boss_apply_player_contact_damage);
                    o->set_draw_fn(KFBossDraw);
                    o->gob_work6 = i;
                    gBossTrackedObjects[i] = o;
                    o->gob_xScale = gob->gob_xScale;
                    o->gob_yScale = gob->gob_yScale;
                    GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(o),
                                                 reinterpret_cast<GXObject *>(gObjectTurtlePointer));
                    result = 1;
                }
            }
        }
        gTurtleBossAttackPhase = 1;
        return result;
    case 1:
        bossObject = static_cast<GXObject *>(gObjectBossPointer);
        if (++gTurtleBossHeadExtensionProgress < 8 && bossObject->gob_xpos <= 0x1960000 &&
            bossObject->gob_ypos <= 0xda0000 && bossObject->gob_xpos >= 0x200000) {
            turtle_boss_extend_head_along_attack_curve(bossObject);
            for (p = gBossTrackedObjects; p < gBossTrackedObjects + 10; p++)
                result = turtle_boss_move_head_toward_target_along_curve(static_cast<GXObject *>(*p));
            return result;
        }
        gTurtleBossHeadExtensionProgress--;
        gTurtleBossAttackPhase = 2;
        return 0;
    case 2:
        gTurtleBossHeadExtensionProgress--;
        turtle_boss_extend_head_along_attack_curve(static_cast<GXObject *>(gObjectBossPointer));
        for (p = gBossTrackedObjects; p < gBossTrackedObjects + 10; p++)
            result = turtle_boss_move_head_toward_target_along_curve(static_cast<GXObject *>(*p));
        result = gTurtleBossHeadExtensionProgress;
        if (result <= 0)
            gTurtleBossAttackPhase = 3;
        return result;
    case 3:
        gTurtleBossAttackPhase = 4;
        return 3;
    case 4:
        GOB_RemoveMapObject(reinterpret_cast<GXObject *>(gObjectBossPointer));
        gObjectBossPointer = 0;
        for (p = gBossTrackedObjects; p < gBossTrackedObjects + 10; p++) {
            GOB_RemoveMapObject(static_cast<GXObject *>(*p));
            *p = 0;
        }
        gTurtleBossAttackPhase = 0;
        return 1;
    default:
        crt_print_formatted_stdout(gObjectBossDebugMessage, gTurtleBossAttackPhase);
        return 0;
    }
    return 0;
}
}
