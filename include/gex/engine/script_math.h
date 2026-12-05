#pragma once

#include "gex/engine/archive_file.h"
#include "gex/engine/fixed_arithmetic.h"

namespace gex {
struct ScriptMathFlags {
    uint8_t carry, overflow, zero, negative;
};

struct ScriptMathState {
    int32_t work, secondary;
    ScriptMathFlags flags;
};

inline void script_math_nz(ScriptMathFlags &flags, uint32_t result) {
    flags.zero = result == 0;
    flags.negative = (result & UINT32_C(0x80000000)) != 0;
}

inline void script_math_overflow(ScriptMathFlags &flags, uint32_t lhs, uint32_t rhs, uint32_t result) {
    flags.overflow = ((~(lhs ^ rhs) & (lhs ^ result)) & UINT32_C(0x80000000)) != 0;
}

// Handles only numeric opcodes; other instructions remain with the interpreter.
inline bool execute_script_math(uint8_t opcode, unsigned char *&cursor, ScriptMathState &state, uint32_t object_flags) {
    uint32_t operand;
    switch (opcode) {
    case 24:
    case 25:
    case 26:
    case 27:
    case 28:
    case 29:
    case 30:
    case 37:
    case 40:
    case 55:
        operand = archive_word(cursor);
        cursor += 4;
        break;
    case 44:
        operand = 0;
        break;
    case 45:
        operand = static_cast<uint32_t>(state.secondary);
        break;
    default:
        return false;
    }

    const auto lhs = static_cast<uint32_t>(state.work);
    uint32_t result;
    switch (opcode) {
    case 24:
        state.work = signed_word_value(operand);
        return true;
    case 25:
        result = lhs & operand;
        break;
    case 26:
        result = lhs | operand;
        break;
    case 27:
        result = lhs + operand;
        state.flags.carry = lhs > result || operand > result;
        script_math_overflow(state.flags, lhs, operand, result);
        break;
    case 28:
    case 30:
    case 45: {
        const uint32_t neg = 0u - operand;
        result = lhs + neg;
        // Preserve the recovered carry rules, including subtraction/comparison.
        state.flags.carry = opcode == 28 ? neg > lhs : lhs < neg;
        script_math_overflow(state.flags, lhs, neg, result);
        break;
    }
    case 29:
        result = static_cast<uint32_t>(wrap_multiply(state.work, signed_word_value(operand)));
        break;
    case 37:
        result = object_flags & operand;
        break;
    case 40: {
        const uint32_t neg = 0u - lhs;
        result = operand + neg;
        state.flags.carry = operand < neg;
        script_math_overflow(state.flags, operand, neg, result);
        break;
    }
    case 44: {
        const auto saved = state.work;
        state.work = state.secondary;
        state.secondary = saved;
        return true;
    }
    case 55:
        result = lhs ^ operand;
        break;
    default:
        return false;
    }
    script_math_nz(state.flags, result);
    if (opcode != 30 && opcode != 37 && opcode != 45)
        state.work = signed_word_value(result);
    return true;
}
} // namespace gex
