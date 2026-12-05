#include "gex/engine/script_api.h"
#include "gex/engine/script_returns.h"
#include "gex/game/encounter_scripts.h"
#include "gex/platform/fs.h"
#include "gex/platform/memory.h"

namespace gex {
namespace {
struct ScriptReturn {
    const EncounterScript *state;
    int depth;
    unsigned char *address;
    ScriptReturn *next;
};

ScriptReturn *returns;
char stack_error[] = "invalid script return stack";
char allocation_error[] = "could not allocate script return stack";
} // namespace

void push_script_return(EncounterScript *state, unsigned char *address) {
    if (state->state[1] < 0 || state->state[1] >= 4)
        SCRIPT_ExitScriptError(stack_error);
    if (!state->state[1])
        discard_script_returns(state);
    auto *entry = static_cast<ScriptReturn *>(gex_allocate(sizeof(ScriptReturn), false));
    if (!entry)
        SCRIPT_ExitScriptError(allocation_error);
    *entry = {state, state->state[1] + 1, address, returns};
    returns = entry;
    ++state->state[1];
}

unsigned char *pop_script_return(EncounterScript *state) {
    if (state->state[1] <= 0 || state->state[1] > 4)
        SCRIPT_ExitScriptError(stack_error);
    auto **link = &returns;
    while (*link && ((*link)->state != state || (*link)->depth != state->state[1]))
        link = &(*link)->next;
    if (!*link)
        SCRIPT_ExitScriptError(stack_error);
    auto *entry = *link;
    auto *address = entry->address;
    *link = entry->next;
    gex_deallocate(entry);
    --state->state[1];
    return address;
}

void discard_script_returns(const EncounterScript *state) {
    auto **link = &returns;
    while (*link) {
        auto *entry = *link;
        if (entry->state == state) {
            *link = entry->next;
            gex_deallocate(entry);
        } else {
            link = &entry->next;
        }
    }
}

void close_script_return_stacks() {
    while (returns) {
        auto *entry = returns;
        returns = entry->next;
        gex_deallocate(entry);
    }
}
} // namespace gex
