#pragma once

namespace gex {
using ScriptNative = unsigned char *(*)(unsigned char *, void *);
constexpr unsigned script_native_count = 86;
unsigned char *call_script_native(unsigned index, unsigned char *cursor, void *object);
} // namespace gex

extern "C" {
extern gex::ScriptNative const gScriptNativeFunctionTable[gex::script_native_count];
}
