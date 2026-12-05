#pragma once

struct EncounterScript;

namespace gex {
void push_script_return(EncounterScript *state, unsigned char *address);
unsigned char *pop_script_return(EncounterScript *state);
void discard_script_returns(const EncounterScript *state);
void close_script_return_stacks();
} // namespace gex
