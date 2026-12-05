#pragma once

#include <cstdint>

namespace gex {

struct ObjectDefinition {
    void *init;
    void *doit;
    void *draw;
    void *clid;
    uint32_t score;
    uint32_t flags;
};

} // namespace gex

extern "C" const gex::ObjectDefinition kGameObjectDefinitions[];
extern "C" const gex::ObjectDefinition kGameObjectDefinitions[];
