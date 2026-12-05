#include "gex/engine/globals.h"
#include "gex/engine/level_api.h"
#include "gex/engine/script_api.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/engine/script_native.h"
#include "gex/engine/color_hsv.h"
#include "gex/game/object.h"
#include "gex/engine/glob_runtime.h"
#include "gex/game/level_state.h"
#include "gex/game/level_blocks.h"
#include "gex/game/globals.h"
#include "gex/game/input_api.h"
#include "gex/game/object_api.h"
#include "gex/game/ui_api.h"

// --- script_add_score_from_table ---
extern "C" {

extern "C" unsigned char *SCRIPT_AddScoreFromTable(unsigned char *value, void *script_object) {
    auto *object = static_cast<void *>(script_object);
    AddVisualScoreFromTable(reinterpret_cast<void **>(object), 0, 0);
    return value;
}
}

// --- script_add_visual_score ---
extern "C" {

extern "C" unsigned char *SCRIPT_AddVisualScore(unsigned char *value, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    AddVisualScore(object, gScriptWorkRegister, 0, 0);
    return value;
}
}

// --- script_add_voice_entries ---
extern "C" {

extern "C" unsigned char *SCRIPT_AddVoiceEntries(unsigned char *scriptCursor, void *script_object) {
    VSIT_PlayVoiceSituation((unsigned int)*scriptCursor);
    return scriptCursor + 1;
}
}

// --- script_adjust_plut ---
extern "C" {
extern "C" GXObFrame *GOB_GetCurrentFrame(GXObject *);

extern "C" unsigned char *SCRIPT_AdjustPlut(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    int paletteStart = SCRIPT_GetUInt(&script);
    int paletteLength = SCRIPT_GetUInt(&script);
    int paletteOffset = SCRIPT_GetUInt(&script);
    auto *frame = GOB_GetCurrentFrame(object);
    if (frame && frame->extras && *frame->extras) {
        AdjustPlut((*frame->extras)->palette, &object->gob_extra118[1], paletteStart, paletteLength, paletteOffset);
        object->set_plut(&object->gob_extra118[1]);
    }
    return script;
}
}

// --- script_adjust_screen_palette ---
extern "C" void GFX_Fade(unsigned int, unsigned int, unsigned int, unsigned int, unsigned int, unsigned int,
                         unsigned int);

extern "C" unsigned char *SCRIPT_AdjustScreenPalette(unsigned char *scriptCursor, void *script_object) {
    unsigned int fadeDuration;
    unsigned int fadeStartRed;
    unsigned int fadeStartGreen;
    unsigned int fadeStartBlue;
    unsigned int fadeEndRed;
    unsigned int fadeEndGreen;
    unsigned int fadeEndBlue;

    fadeDuration = EVENT_ExtractUShort(&scriptCursor);
    fadeStartRed = *scriptCursor++;
    fadeStartGreen = *scriptCursor++;
    fadeStartBlue = *scriptCursor++;
    fadeEndRed = *scriptCursor++;
    fadeEndGreen = *scriptCursor++;
    fadeEndBlue = *scriptCursor++;
    GFX_Fade(fadeDuration, fadeStartRed, fadeStartGreen, fadeStartBlue, fadeEndRed, fadeEndGreen, fadeEndBlue);
    return scriptCursor;
}

// --- script_break_tiles ---
extern "C" {
unsigned int PlayerTryBreakStuff(int, int);
}
typedef unsigned int uint;
extern "C" {
extern "C" unsigned char *SCRIPT_BreakTiles(unsigned char *value, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    PlayerTryBreakStuff((uint)object->gob_xpos, (uint)object->gob_ypos);
    return value;
}
}

// --- script_cel_to_quad ---
extern "C" {

int GOB_GetHotSpot(GXObject *gob, int index, int flag, int *x, int *y);
void GOB_DisplayCelToQuad(GXObject *gob, int cel, int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3);
extern "C" unsigned char *SCRIPT_CelToQuad(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int i;
    int hx;
    int hy;
    int minX;
    int minY;
    int maxX;
    int maxY;
    int group;
    int frame;
    int savedGroup;
    int savedFrame;
    int ys[4];
    int xs[4];
    int hotSpotIndices[4];
    savedGroup = gob->gob_currentFrameGroup;
    savedFrame = gob->gob_currentFrameIndex;
    group = *script++;
    frame = *script++;
    minX = SCRIPT_GetUInt(&script);
    minY = SCRIPT_GetUInt(&script);
    maxX = SCRIPT_GetUInt(&script);
    maxY = SCRIPT_GetUInt(&script);
    hotSpotIndices[0] = *script++;
    hotSpotIndices[1] = *script++;
    hotSpotIndices[2] = *script++;
    hotSpotIndices[3] = *script++;
    script++;
    for (i = 0; i < 4; i++) {
        if (GOB_GetHotSpot(gob, hotSpotIndices[i], 0, &hx, &hy)) {
            if (gob->parent()) {
                xs[i] = gob->parent()->gob_xpos + hx;
                ys[i] = gob->parent()->gob_ypos + hy;
            } else {
                xs[i] = gob->gob_xpos + hx;
                ys[i] = gob->gob_ypos + hy;
            }
            if (xs[i] < minX)
                xs[i] = minX;
            if (xs[i] > maxX)
                xs[i] = maxX;
            if (ys[i] < minY)
                ys[i] = minY;
            if (ys[i] > maxY)
                ys[i] = maxY;
            xs[i] -= gCameraXPosition;
            ys[i] -= gCameraYPosition;
        }
    }
    gob->gob_currentFrameGroup = group;
    gob->gob_currentFrameIndex = frame;
    GOB_DisplayCelToQuad(gob, 0, xs[0], ys[0], xs[1], ys[1], xs[2], ys[2], xs[3], ys[3]);
    gob->gob_currentFrameGroup = savedGroup;
    gob->gob_currentFrameIndex = savedFrame;
    return script;
}
}

// --- script_check_contour ---
extern "C" {

extern "C" unsigned char *SCRIPT_CheckContour(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int dx;
    int dy;
    unsigned int contourId;
    dx = SCRIPT_GetUInt(&script);
    dx <<= 16;
    dy = SCRIPT_GetUInt(&script) << 16;
    contourId = gex::object_block_contour(gBlockAnims, gob->gob_xpos + dx, gob->gob_ypos + dy);
    if (contourId & 0xfff) {
        if (!M1_GetContourDataFromID(reinterpret_cast<const gex::LevelState *>(gBlockAnims), contourId,
                                     (gob->gob_xpos + dx) & 0x1fffff))
            gScriptWorkRegister = 0;
        else
            gScriptWorkRegister = 1;
    } else
        gScriptWorkRegister = 0;
    return script;
}
}

// --- script_clear_controller ---

extern "C" {

extern "C" unsigned char *SCRIPT_ClearController(unsigned char *script, void *script_object) {
    unsigned int controllerIndex;
    unsigned int offset;
    unsigned char *base;

    controllerIndex = *script;
    offset = controllerIndex * 0x24;
    base = reinterpret_cast<unsigned char *>(&gInputControllers);
    base[offset + 0] = 0;
    base[offset + 1] = 0;
    base[offset + 2] = 0;
    base[offset + 3] = 0;
    base[offset + 4] = 0;
    base[offset + 5] = 0;
    base[offset + 6] = 0;
    base[offset + 7] = 0;
    base[offset + 8] = 0;
    base[offset + 9] = 0;
    base[offset + 10] = 0;
    base[offset + 11] = 0;
    base[offset + 15] = 0;
    base[offset + 16] = 0;
    base[offset + 17] = 0;
    base[offset + 18] = 0;
    base[offset + 19] = 0;
    base[offset + 20] = 0;
    gInputActionBits = 0;
    base[offset + 21] = 0;
    base[offset + 22] = 0;
    base[offset + 23] = 0;
    base[offset + 24] = 0;
    base[offset + 25] = 0;
    base[offset + 26] = 0;
    return script + 1;
}
}

// --- script_copy_field_to_children ---
typedef unsigned char byte;
typedef unsigned int uint;

extern "C" {
extern "C" unsigned char *SCRIPT_CopyFieldToChildren(unsigned char *scriptCursor, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    uint fieldIndex;
    int32_t fieldValue;
    GXObject *child;

    fieldIndex = *scriptCursor++;
    fieldValue = *object->scalar_field_ptr(fieldIndex);
    for (child = object->child(); child != 0; child = child->sibling()) {
        *child->scalar_field_ptr(fieldIndex) = fieldValue;
    }
    return scriptCursor;
}
}

// --- script_copy_field_to_parent ---
extern "C" {
extern "C" unsigned char *SCRIPT_CopyFieldToParent(unsigned char *scriptCursor, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    GXObject *parent;
    unsigned int idx;
    int32_t value;
    unsigned char *result;

    idx = *scriptCursor;
    result = scriptCursor + 1;
    value = *object->scalar_field_ptr(idx);
    parent = object->parent();
    if (parent != 0) {
        *parent->scalar_field_ptr(idx) = value;
    }
    return result;
}
}

// --- script_copy_field_to_root ---
extern "C" {

extern "C" unsigned char *SCRIPT_CopyFieldToRoot(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int field = *script++;
    int value = *gob->scalar_field_ptr(field);
    GXObject *root = gob;
    while (root->parent())
        root = root->parent();
    *root->scalar_field_ptr(field) = value;
    return script;
}
}

// --- script_display_behind_parent ---
extern "C" {

extern "C" unsigned char *SCRIPT_DisplayBehindParent(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    if (object->parent() != nullptr) {
        GOB_PutObjectBehindObject(object, object->parent());
        return script;
    }
    GOB_PutObjectBehindObject(object, static_cast<GXObject *>(gScriptObjectToPlaceBehind));
    return script;
}
}

// --- script_do_event ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

extern int gScriptObjectTypeFilterEnabled;
extern int gScriptObjectTypeFilter;

unsigned char *GOB_RunScript(GXObject *, EncounterScript *, unsigned char *);
extern const char *const gScriptEventNames[];
extern const char kStrObjectRuntimeScriptP[];

void *SCRIPT_DoEvent(GXObject *object, EncounterScript *encounterScript, void *script, int eventNumber) {
    if (gScriptObjectTypeFilterEnabled != 0 && object->gob_type == gScriptObjectTypeFilter) {
        TracePrintf_Debug(kStrObjectRuntimeScriptP, gScriptEventNames[eventNumber + 1], script);
    }
    return GOB_RunScript(object, encounterScript, static_cast<unsigned char *>(script));
}
}

// --- script_exit_script_error ---
extern "C" {
extern char kStrObjectRuntimeSCRIPT[];
void assert_fail(const char *format, ...);
[[noreturn]] void gex_exit(int);

void SCRIPT_ExitScriptError(char *message) {
    assert_fail(kStrObjectRuntimeSCRIPT, message);
    gex_exit(-1);
}
}

// --- script_force_voice_situation ---
extern "C" {

extern "C" unsigned char *SCRIPT_ForceVoiceSituation(unsigned char *scriptCursor, void *script_object) {
    VSIT_ForceVoiceSituation((unsigned int)*scriptCursor);
    return scriptCursor + 1;
}
}

// --- script_forced_voice_situation_ready ---
extern "C" {

extern "C" unsigned char *SCRIPT_ForcedVoiceSituationReady(unsigned char *script, void *script_object) {
    gScriptWorkRegister = VSIT_ForcedVoiceSituationReady();
    return script;
}
}
