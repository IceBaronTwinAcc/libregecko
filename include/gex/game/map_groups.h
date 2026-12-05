#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

struct Glob;

namespace gex {

struct MapProperty {
    uint32_t field_code;
    int32_t int_value;
    void *ptr_value;
};

struct MapGroupEntry {
    Glob *glob;
    std::vector<MapProperty> properties;
};

struct ResolvedMapData {
    std::vector<std::vector<MapGroupEntry>> groups;
    std::unordered_map<const unsigned char *, std::vector<MapProperty>> intro_properties;

    const std::vector<MapProperty> *find_intro_properties(const unsigned char *intro) const {
        const auto it = intro_properties.find(intro);
        return it == intro_properties.end() ? nullptr : &it->second;
    }
};

} // namespace gex

extern "C" {
extern gex::MapGroupEntry *gLevelMapGroups;
extern Glob *gScriptWorkLoadData;
}
