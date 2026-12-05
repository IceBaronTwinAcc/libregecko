#include "gex/game/globals.h"
#include "gex/game/gob.h"
#include "gex/engine/debug.h"
#include "gex/game/object.h"
#include "gex/engine/script_math.h"
#include "gex/engine/archive_file.h"
#include "gex/engine/script_returns.h"
#include "gex/engine/script_native.h"
#include "gex/engine/script_images.h"
#include "gex/game/map_groups.h"
#include "gex/engine/script_api.h"
#include "gex/engine/archive_api.h"
#include "gex/engine/globals.h"

// Script bytes come from game assets; image_data.s binds dispatch entries to source functions.
extern "C" {

extern char kStrObjectRuntimeSCRIPTMESSAGE[];

extern int gScriptMathOperandA;
extern unsigned char gScriptMathLessThanFlag;
extern unsigned char gScriptMathOverflowFlag;
extern unsigned char gScriptMathZeroFlag;
extern unsigned char gScriptMathNegativeFlag;
extern int gScriptMathOperandB;
extern char kStrObjectRuntimeSPAWN[];
extern GXObject *GOB_AddObjectByIndex(int, int, int, unsigned int);
}
static int script_local_index(const unsigned char *operand) {
    const auto value = gex::archive_half(operand);
    // Retail local-word offsets are signed only at even logical positions.
    return gex::script_image_odd_offset(operand) ? value : gex::signed_half_value(value);
}
static int32_t scalar_field_word(GXObject *gob, int index) {
    int32_t *field = gob->scalar_field_ptr(index);
    return field ? *field : 0;
}
#define nz(value)                                                                                                      \
    do {                                                                                                               \
        gScriptMathZeroFlag = (int)(value) == 0;                                                                       \
        gScriptMathNegativeFlag = (int)(value) < 0;                                                                    \
    } while (0)
#define cmp(a, b)                                                                                                      \
    do {                                                                                                               \
        unsigned int lhs_ = (a);                                                                                       \
        unsigned int neg_ = 0U - (b);                                                                                  \
        unsigned int result_ = lhs_ + neg_;                                                                            \
        nz(result_);                                                                                                   \
        gScriptMathLessThanFlag = lhs_ < neg_;                                                                         \
        if (!((lhs_ ^ neg_) & 0x80000000U) && ((lhs_ ^ result_) & 0x80000000U))                                        \
            gScriptMathOverflowFlag = 1;                                                                               \
        else                                                                                                           \
            gScriptMathOverflowFlag = 0;                                                                               \
    } while (0)
extern "C" unsigned char *GOB_RunScript(GXObject *gob, EncounterScript *state, unsigned char *script) {
    if (!state->state[1])
        gex::discard_script_returns(state);
    volatile unsigned char running = 1;
    if (state->state[0]) {
        state->state[0] = gex::wrap_subtract(state->state[0], 1);
        return script;
    }
    do {
        unsigned char op = *script;
        if (!(op & 0x80)) {
            unsigned int x = *script++;
            gob->gob_xpos = gex::wrap_add(gob->gob_xpos, gex::arithmetic_shift(gex::signed_word_value(x << 25), 9));
            unsigned int y = *script++;
            gob->gob_ypos = gex::wrap_add(gob->gob_ypos, gex::arithmetic_shift(gex::signed_word_value(y << 25), 9));
            if (!(y & 0x80))
                running = 0;
        } else {
            unsigned char *next = script + 1;
            unsigned int value;
            int index;
            short offset;
            gex::ScriptMathState math{
                gScriptMathOperandA,
                gScriptMathOperandB,
                {gScriptMathLessThanFlag, gScriptMathOverflowFlag, gScriptMathZeroFlag, gScriptMathNegativeFlag}};
            if (gex::execute_script_math(op & 0x7f, next, math, (op & 0x7f) == 37 ? gob->gob_flags : 0)) {
                gScriptMathOperandA = math.work;
                gScriptMathOperandB = math.secondary;
                gScriptMathLessThanFlag = math.flags.carry;
                gScriptMathOverflowFlag = math.flags.overflow;
                gScriptMathZeroFlag = math.flags.zero;
                gScriptMathNegativeFlag = math.flags.negative;
                script = next;
                continue;
            }
            switch (op & 0x7f) {
            case 1:
                next = 0;
                running = 0;
                break;
            case 2:
                ++next;
                running = 0;
                state->state[0] = next[-1];
                break;
            case 3:
                ++next;
                gob->gob_currentFrameGroup = next[-1];
                ++next;
                running = 0;
                gob->gob_currentFrameIndex = next[-1];
                break;
            case 4:
                ++next;
                gob->gob_currentFrameGroup = next[-1];
                ++next;
                gob->gob_currentFrameIndex = next[-1];
                break;
            case 5:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                next += offset - 2;
                break;
            case 10:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                gex::push_script_return(state, next);
                next += offset - 2;
                break;
            case 11:
                next = gex::pop_script_return(state);
                break;
            case 12:
                gex::pop_script_return(state);
                break;
            case 13: {
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                gScriptWorkRegister = gScriptMathOperandA;
                next = gex::call_script_native(static_cast<uint16_t>(offset), next, gob);
                gScriptMathOverflowFlag = 0;
                value = gScriptWorkRegister;
                gScriptMathOperandA = gex::signed_word_value(value);
                gScriptMathZeroFlag = value == 0;
                gScriptMathLessThanFlag = 0;
                gScriptMathNegativeFlag = (value & UINT32_C(0x80000000)) != 0;
                break;
            }
            case 14:
                SCRIPT_ExitScriptError(kStrObjectRuntimeSPAWN);
                break;
            case 15:
                next += 2;
                value = gex::archive_half(next - 2);
                gob->gob_xpos = gex::signed_word_value(value << 16);
                next += 2;
                value = gex::archive_half(next - 2);
                gob->gob_ypos = gex::signed_word_value(value << 16);
                break;
            case 16:
                next += 2;
                value = gex::archive_half(next - 2);
                gob->gob_xpos = gex::signed_word_value(value << 16);
                next += 2;
                value = gex::archive_half(next - 2);
                gob->gob_ypos = gex::signed_word_value(value << 16);
                break;
            case 17: {
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                unsigned char parent = *next++;
                gScriptObjectToPlaceBehind = gob;
                GXObject *volatile created;
                if (!parent)
                    created = GOB_AddObject((unsigned short)offset, gob->gob_xpos, gob->gob_ypos, gob->load_data());
                else
                    created = GOB_AddObjectByIndex((unsigned short)offset, gob->gob_xpos, gob->gob_ypos,
                                                   scalar_field_word(gob, parent));
                GXObject *snapshot = created;
                if (snapshot) {
                    GOB_PutObjectInfrontOfObject(reinterpret_cast<GXObject *>(snapshot),
                                                 reinterpret_cast<GXObject *>(gob));
                    gob = created;
                }
                nz(created != nullptr);
                gScriptMathLessThanFlag = gScriptMathOverflowFlag = 0;
                break;
            }
            case 19:
                next += 2;
                break;
            case 20: {
                ++next;
                unsigned char gidx = next[-1];
                if (gidx == 0x47) {
                    gScriptWorkLoadData = static_cast<Glob *>(gScriptCurrentGlob);
                    gScriptMathOperandA = gScriptWorkLoadData ? 1 : 0;
                } else if (gidx == 0x48) {
                    gScriptWorkLoadData = static_cast<Glob *>(gArchiveIdlPointer);
                    gScriptMathOperandA = gScriptWorkLoadData ? 1 : 0;
                } else {
                    gScriptMathOperandA = *static_cast<int *>(gObjectScriptVariablePointers[gidx]);
                }
                nz(gScriptMathOperandA);
                gScriptMathLessThanFlag = gScriptMathOverflowFlag = 0;
                break;
            }
            case 21:
                next += 2;
                index = script_local_index(next - 2);
                gScriptMathOperandA = gex::signed_word_value(gex::archive_word(next + index - 4));
                nz(gScriptMathOperandA);
                gScriptMathLessThanFlag = gScriptMathOverflowFlag = 0;
                break;
            case 22:
                next += 2;
                index = script_local_index(next - 2);
                gex::write_archive_word(next + index - 4, static_cast<uint32_t>(gScriptMathOperandA));
                break;
            case 23:
                ++next;
                gScriptMathOperandA = scalar_field_word(gob, next[-1]);
                nz(gScriptMathOperandA);
                gScriptMathLessThanFlag = gScriptMathOverflowFlag = 0;
                break;
            case 31:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathZeroFlag != 0)
                    next += offset - 2;
                break;
            case 32:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathZeroFlag == 0)
                    next += offset - 2;
                break;
            case 33:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathNegativeFlag == 0)
                    next += offset - 2;
                break;
            case 34:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathNegativeFlag != 0)
                    next += offset - 2;
                break;
            case 35:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathLessThanFlag != 0)
                    next += offset - 2;
                break;
            case 36:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathLessThanFlag == 0)
                    next += offset - 2;
                break;
            case 49:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (!gScriptMathZeroFlag && gScriptMathNegativeFlag == gScriptMathOverflowFlag)
                    next += offset - 2;
                break;
            case 50:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathNegativeFlag == gScriptMathOverflowFlag)
                    next += offset - 2;
                break;
            case 51:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathNegativeFlag != gScriptMathOverflowFlag)
                    next += offset - 2;
                break;
            case 52:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathZeroFlag || gScriptMathNegativeFlag != gScriptMathOverflowFlag)
                    next += offset - 2;
                break;
            case 53:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (!gScriptMathZeroFlag && gScriptMathLessThanFlag)
                    next += offset - 2;
                break;
            case 54:
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                if (gScriptMathZeroFlag || !gScriptMathLessThanFlag)
                    next += offset - 2;
                break;
            case 38:
                index = *(volatile unsigned char *)next;
                ++next;
                *static_cast<int *>(gObjectScriptVariablePointers[index]) = *(volatile int *)&gScriptMathOperandA;
                break;
            case 39: {
                index = *(volatile unsigned char *)next;
                ++next;
                int32_t *field = gob->scalar_field_ptr(index);
                if (field)
                    *field = *(volatile int *)&gScriptMathOperandA;
                break;
            }
            case 41:
                index = gob->gob_currentFrameIndex;
                running = 0;
                gob->gob_currentFrameIndex = gex::wrap_add(index, 1);
                break;
            case 42:
                gob->gob_currentFrameIndex = gex::wrap_add(gob->gob_currentFrameIndex, 1);
                break;
            case 43: {
                unsigned char slot = *next++;
                next += 2;
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                gob->set_script_ptr(slot, next + offset - 2);
                break;
            }
            case 56: {
                unsigned char *message = ++next;
                next += next[-1];
                if (gDebugVar > 1)
                    TracePrintf_Debug(reinterpret_cast<const char *>(kStrObjectRuntimeSCRIPTMESSAGE), message);
                break;
            }
            case 57: {
                for (int i = 0; i < 12; ++i) {
                    gob->gob_events[i].eventNumber = 0;
                    gob->gob_events[i].set_callback(nullptr);
                }
                break;
            }
            case 58: {
                ++next;
                unsigned char *slot_byte = next;
                ++next;
                next += 2;
                GXObjectEvent *event = &gob->gob_events[slot_byte[-1]];
                event->eventNumber = next[-3];
                offset = gex::signed_half_value(gex::archive_half(next - 2));
                event->set_callback(next + offset - 2);
                break;
            }
            case 59:
                ++next;
                gob->gob_events[next[-1]].eventNumber = 0;
                break;
            case 61:
                gob = static_cast<GXObject *>(gScriptObjectToPlaceBehind);
                break;
            default:
                break;
            }
            script = next;
        }
    } while (running);
    return script;
}
