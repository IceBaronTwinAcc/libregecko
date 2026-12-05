#pragma once

#include <stdint.h>
#include <string.h>

// Native script cursor.
struct EncounterScript {
    unsigned char *script;
    int32_t state[7];
};

using EntityScript = EncounterScript;

constexpr unsigned encounter_primary_scripts = 6;
constexpr unsigned encounter_secondary_scripts = 40;

inline EncounterScript to_entity_script(const EncounterScript &source) {
    return source;
}

inline EncounterScript from_entity_script(const EncounterScript &slot) {
    return slot;
}

inline void store_entity_script(void *destination, const EncounterScript &source) {
    memcpy(destination, &source, sizeof(source));
}

struct GXObject;
extern "C" {
extern EncounterScript encounter_scripts[encounter_primary_scripts + encounter_secondary_scripts];
extern GXObject *gObjectEncounterEmitterCameraTarget, *gObjectEncounterController;
}
