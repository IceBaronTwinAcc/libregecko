#include "gex/platform/asset_setup.h"

namespace gex {

bool platform_show_asset_prompt(const char *, const char *) {
    return false;
}

void platform_show_asset_error(const char *, const char *) {}

bool platform_pick_asset_folder(const char *, std::filesystem::path &) {
    return false;
}

AssetPickStatus platform_pick_asset_folder_ex(const char *, std::filesystem::path &) {
    return AssetPickStatus::Unavailable;
}

} // namespace gex
