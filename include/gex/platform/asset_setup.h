#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace gex {

enum class AssetPickStatus {
    Selected,
    Cancelled,
    Unavailable,
};

struct AssetPickerHooks {
    bool (*show_prompt)(const char *title, const char *message) = nullptr;
    bool (*pick_folder)(const char *title, std::filesystem::path &out_path) = nullptr;
    void (*show_error)(const char *title, const char *message) = nullptr;
    AssetPickStatus (*pick_folder_ex)(const char *title, std::filesystem::path &out_path) = nullptr;
    void (*on_copy_progress)(std::size_t copied_files, std::size_t total_files, const char *current_file) = nullptr;
};

// Returns true if dir contains the required retail GEX files (case-insensitive).
bool has_required_assets(const std::filesystem::path &dir);

// Returns a list of required retail GEX entries missing from dir (empty if valid).
std::vector<std::string> missing_required_assets(const std::filesystem::path &dir);

// Returns picked (or picked/Gex, case-insensitive) if it has the required assets, else empty path.
std::filesystem::path resolve_asset_source_root(const std::filesystem::path &picked);

// Recursively copies all files and subdirectories from source into dest.
bool copy_assets_to_dir(const std::filesystem::path &source, const std::filesystem::path &dest,
                        std::string *error_out = nullptr,
                        void (*on_progress)(std::size_t copied_files, std::size_t total_files,
                                            const char *current_file) = nullptr);

// Shows the prompt, loops the folder picker until valid assets are chosen (or cancelled),
// and copies them into dest_dir.
bool run_interactive_asset_setup(const std::filesystem::path &dest_dir, std::string *error_out = nullptr,
                                 const AssetPickerHooks *hooks = nullptr);

// Platform-specific native popup, error dialog, and folder picker hooks.
bool platform_show_asset_prompt(const char *title, const char *message);
void platform_show_asset_error(const char *title, const char *message);
bool platform_pick_asset_folder(const char *title, std::filesystem::path &out_path);
AssetPickStatus platform_pick_asset_folder_ex(const char *title, std::filesystem::path &out_path);

} // namespace gex
