#pragma once

extern "C" {
extern char *STRING_DEMO;
extern const char kStrArchiveStartupAssetsFreeBlocks[];
extern const char kStrGraphicsRuntimeEmptyImageP[];
extern const char kStrGraphicsRuntimeInvalid8BppClutCache[];
extern const char kStrGraphicsRuntimeInvalidCacheSlotNumber[];
extern const char kStrGraphicsRuntimeInvalidClutCacheSlotNumber[];
extern char kStrLevelRuntime[];
extern const char kStrObjectRuntimeObjectTypCollideMarkedRemoval[];
extern char kStrObjectRuntimeObjectType[];
extern const char kStrObjectRuntimeProcessingCollisionsFreeList[];
}

#include <cstddef>
#include <cstdint>

namespace gex {
bool load_retail_strings(const char *path);
bool load_retail_strings_from_bytes(const std::uint8_t *data, std::size_t size, const char *source_name);
}
