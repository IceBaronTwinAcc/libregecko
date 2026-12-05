#include "gex/engine/script_math.h"

#include <cassert>

static void immediate(uint8_t opcode, uint32_t value, gex::ScriptMathState &state) {
    unsigned char storage[5]{};
    gex::write_archive_word(storage + 1, value);
    auto *cursor = storage + 1;
    assert(gex::execute_script_math(opcode, cursor, state, UINT32_C(0x80000000)));
    assert(cursor == storage + 5);
}

int main() {
    gex::ScriptMathState state{0, 0, {1, 1, 1, 1}};
    immediate(24, INT32_MAX, state);
    assert(state.work == INT32_MAX && state.flags.zero && state.flags.negative);
    immediate(27, 1, state);
    assert(state.work == INT32_MIN && !state.flags.carry && state.flags.overflow);
    assert(!state.flags.zero && state.flags.negative);
    immediate(29, UINT32_MAX, state);
    assert(state.work == INT32_MIN && state.flags.overflow && state.flags.negative);
    immediate(55, UINT32_MAX, state);
    assert(state.work == INT32_MAX && !state.flags.negative && state.flags.overflow);
    immediate(27, UINT32_C(0x80000001), state);
    assert(state.work == 0 && state.flags.carry && !state.flags.overflow && state.flags.zero);

    immediate(24, UINT32_C(0x80000000), state);
    immediate(28, 1, state);
    assert(state.work == INT32_MAX && state.flags.carry && state.flags.overflow);
    immediate(30, UINT32_MAX, state);
    assert(state.work == INT32_MAX && state.flags.negative && state.flags.overflow);
    immediate(40, UINT32_MAX, state);
    assert(state.work == INT32_MIN && !state.flags.overflow && !state.flags.zero);
    immediate(37, UINT32_MAX, state);
    assert(state.work == INT32_MIN && state.flags.negative);
    immediate(37, 0, state);
    assert(state.work == INT32_MIN && state.flags.zero && !state.flags.negative);

    state.secondary = INT32_MAX;
    auto *cursor = static_cast<unsigned char *>(nullptr);
    assert(gex::execute_script_math(44, cursor, state, 0));
    assert(!cursor && state.work == INT32_MAX && state.secondary == INT32_MIN);
    assert(state.flags.zero && !state.flags.negative);
    assert(gex::execute_script_math(45, cursor, state, 0));
    assert(!cursor && state.work == INT32_MAX && state.flags.negative && state.flags.carry);
    const auto before = state;
    assert(!gex::execute_script_math(13, cursor, state, 0));
    assert(!cursor && state.work == before.work && state.secondary == before.secondary);
    assert(state.flags.carry == before.flags.carry && state.flags.zero == before.flags.zero);

    immediate(25, UINT32_C(0xff00ff00), state);
    assert(static_cast<uint32_t>(state.work) == UINT32_C(0x7f00ff00));
    immediate(26, UINT32_C(0x80000000), state);
    assert(static_cast<uint32_t>(state.work) == UINT32_C(0xff00ff00) && state.flags.negative);
    return 0;
}
