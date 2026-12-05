#include "gex/engine/script_api.h"
#include "gex/engine/globals.h"
#include "gex/engine/audio_api.h"
#include "gex/engine/debug.h"
#include "gex/engine/script_native.h"
#include "gex/engine/render_api.h"
#include "gex/engine/spatial_sound.h"
#include "gex/game/object.h"
#include "gex/game/collision_api.h"
#include "gex/game/core_api.h"
#include "gex/game/object_api.h"

// --- script_play_sound ---
extern "C" {
extern "C" unsigned char *SCRIPT_PlaySound(unsigned char *script, void *script_object) {
    auto *object = static_cast<unsigned *>(script_object);
    unsigned sound = EVENT_ExtractUShort(&script);
    snd_play_object_sound_default(reinterpret_cast<void **>(object), sound);
    return script;
}
}

// --- script_play_sound_no_position ---
typedef unsigned int uint;
extern "C" {
extern "C" unsigned char *SCRIPT_PlaySoundNoPosition(unsigned char *cursor, void *script_object) {
    uint sound = EVENT_ExtractUShort(&cursor);
    int volume = *cursor++;
    SND_PlaySoundNoPosition(sound, volume >> 1);
    return cursor;
}
}

// --- script_play_sound_with_volume ---
typedef unsigned char uchar;
typedef unsigned int uint;

extern "C" {
void SND_PlaySoundWithVolume(void **, int, int);

extern "C" unsigned char *SCRIPT_PlaySoundWithVolume(unsigned char *cursor, void *script_object) {
    auto *object = static_cast<void **>(script_object);
    uint sound = EVENT_ExtractUShort(&cursor);
    int volume = *cursor++;
    SND_PlaySoundWithVolume(object, sound, volume >> 1);
    return cursor;
}
}

// --- script_play_voice ---
extern "C" {

extern "C" unsigned char *SCRIPT_PlayVoice(unsigned char *scriptCursor, void *script_object) {
    VFX_Play((unsigned int)*scriptCursor);
    return scriptCursor + 1;
}
}

// --- script_play_voice_if_gex_sees_me ---
extern "C" {
// VC4 orders commutative operands/registers by internal symbol numbering,

void voice_play_if_object_faces_nearby_player(GXObject *gob, int voice);
extern "C" unsigned char *SCRIPT_PlayVoiceIfGexSeesMe(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    GXObject *parent;
    int voice;
    int dx;
    int dy;
    int x;
    int y;
    voice = *script++;
    parent = gob->parent();
    if (parent) {
        dx = 0;
        dy = 0;
        x = gob->gob_xpos;
        y = gob->gob_ypos;
        while (parent->parent()) {
            dx += parent->gob_xpos;
            dy += parent->gob_ypos;
            parent = parent->parent();
        }
        gob->gob_xpos = parent->gob_xpos + dx + x;
        gob->gob_ypos = parent->gob_ypos + dy + y;
    }
    voice_play_if_object_faces_nearby_player(gob, voice);
    if (parent) {
        gob->gob_xpos = x;
        gob->gob_ypos = y;
    }
    return script;
}
}

// --- script_print_num_with_font ---
extern "C" {
void PrintWithFont(int x, int y, int font, int a, int b, int c, char *text, GXObject *gob);
extern "C" unsigned char *SCRIPT_PrintNumWithFont(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    char text[4];
    int font;
    font = *script++;
    text[0] = (char)(gScriptWorkRegister / 100);
    if (text[0] == 0)
        text[0] = ' ';
    else
        text[0] += '0';
    text[1] = (char)(gScriptWorkRegister / 10 % 10);
    if (text[0] == ' ' && text[1] == 0)
        text[1] = ' ';
    else
        text[1] += '0';
    text[2] = (char)(gScriptWorkRegister % 10 + '0');
    text[3] = 0;
    PrintWithFont(gob->gob_xpos, gob->gob_ypos, font, 0, 0, -1, text, gob);
    return script;
}
}

// --- script_print_work_register ---
extern "C" {

extern "C" {
extern const char kScriptRoutineCommandRegisterTraceFormat[];
}
extern "C" unsigned char *SCRIPT_PrintWorkRegister(unsigned char *value, void *script_object) {
    if (gDebugVar > 1)
        TracePrintf_Debug(kScriptRoutineCommandRegisterTraceFormat, gScriptWorkRegister);
    return value;
}
}

// --- script_random ---
extern "C" {

extern "C" unsigned char *SCRIPT_Random(unsigned char *script, void *script_object) {
    unsigned int range = SCRIPT_GetUInt(&script);
    gScriptWorkRegister = crt_generate_rand() % (int)range;
    return script;
}
}

// --- script_rez_in ---
extern "C" {
extern "C" unsigned char *SCRIPT_RezIn(unsigned char *value, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    RezInObject(object);
    return value;
}
}

// --- script_rez_out ---
extern "C" {
extern "C" unsigned char *SCRIPT_RezOut(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    RezOutAll(object);
    return script;
}
}

// --- script_set_clid_check_routine ---
extern "C" {
using CollisionCallback = void (*)();
extern CollisionCallback gCollisionNormalCheckCallbackTable[];
unsigned char *SCRIPT_SetCLIDCheckRoutine(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned routineIndex = *script++;
    object->set_check_clid_fn(gCollisionNormalCheckCallbackTable[routineIndex]);
    return script;
}
}

// --- script_set_clid_routine ---
extern "C" {
extern "C" {
extern void *gScriptNativeRoutineTableSecondary[];
}

extern "C" unsigned char *SCRIPT_SetClidRoutine(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned int routineIndex;
    routineIndex = *script;
    object->set_clid_fn(gScriptNativeRoutineTableSecondary[routineIndex]);
    return script + 1;
}
}

// --- script_set_collision_type ---
typedef unsigned char byte;
extern "C" {

extern "C" unsigned char *SCRIPT_SetCollisionType(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    byte collisionType = *script;
    CLD_SetObjectCollisionType(object, (int)collisionType);
    object->gob_flags = (object->gob_flags & 0xfffff0ffu) | ((unsigned int)collisionType << 8);
    return script + 1;
}
}

// --- script_set_display_priority ---
extern "C" {

extern "C" unsigned char *SCRIPT_SetDisplayPriority(unsigned char *script, void *script_object) {
    GOB_SetObjectDisplayPriority(static_cast<GXObject *>(script_object), script[0]);
    return script + 1;
}
}

// --- script_set_doit_routine ---
extern "C" {
extern void *gScriptNativeRoutineTablePrimary[];

unsigned char *SCRIPT_SetDoitRoutine(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned int routineIndex = script[0];
    object->set_doit_fn(gScriptNativeRoutineTablePrimary[routineIndex]);
    return script + 1;
}
}

// --- script_set_draw_routine ---
extern "C" {
extern void *gScriptNativeRoutineTableTertiary[];

unsigned char *SCRIPT_SetDrawRoutine(unsigned char *script, void *script_object) {
    auto *object = static_cast<GXObject *>(script_object);
    unsigned int routineIndex = script[0];
    object->set_draw_fn(gScriptNativeRoutineTableTertiary[routineIndex]);
    return script + 1;
}
}

// --- script_set_link_field ---
extern "C" {

extern "C" unsigned char *SCRIPT_SetLinkField(unsigned char *script, void *script_object) {
    auto *gob = static_cast<GXObject *>(script_object);
    int link = *script++;
    int field = *script++;
    unsigned int value = SCRIPT_GetUInt(&script);
    GXObject *target = gob->field_ptr<GXObject>(link);
    *target->scalar_field_ptr(field) = static_cast<int32_t>(value);
    return script;
}
}
