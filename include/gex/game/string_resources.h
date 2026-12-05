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

namespace gex {
bool load_retail_strings(const char *path);
}
