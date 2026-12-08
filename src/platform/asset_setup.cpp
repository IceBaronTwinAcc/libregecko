#include "gex/platform/asset_setup.h"

#include <algorithm>
#include <cstdio>
#include <system_error>
#include <vector>

namespace gex {

namespace {

constexpr const char *kAssetPromptTitle = "Gex";
constexpr const char *kAssetPromptMessage = "Select the original Gex installation folder";
constexpr const char *kAssetMissingTitle = "Gex — Missing Game Files";
constexpr const char *kAssetUnavailableTitle = "Gex — Folder Picker Unavailable";
constexpr const char *kAssetUnavailableMessage =
    "No native folder picker was found.\n\n"
    "Install zenity, kdialog, or yad, or launch Gex with:\n"
    "  gex --assets-dir /path/to/Gex";

void default_copy_progress(std::size_t copied, std::size_t total, const char *current_file) {
    if (total == 0)
        return;
    if (copied == 1 || copied == total || copied % 10 == 0) {
        std::fprintf(stderr, "Copying GEX assets (%zu/%zu): %s\n", copied, total,
                     current_file ? current_file : "");
    }
}

int fold_ascii(unsigned char ch) {
    return ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
}

bool equal_folded(const std::string &left, const std::string &right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
               return fold_ascii(static_cast<unsigned char>(a)) == fold_ascii(static_cast<unsigned char>(b));
           });
}

std::filesystem::path find_entry_ci(const std::filesystem::path &dir, const std::string &target, bool want_directory) {
    std::error_code ec;
    const auto direct = dir / target;
    const auto direct_status = std::filesystem::status(direct, ec);
    if (!ec && (want_directory ? std::filesystem::is_directory(direct_status)
                               : std::filesystem::is_regular_file(direct_status))) {
        return direct;
    }

    ec.clear();
    std::filesystem::directory_iterator it(dir, ec);
    if (ec)
        return {};
    for (const std::filesystem::directory_iterator end; it != end; it.increment(ec)) {
        if (ec)
            return {};
        const auto name = it->path().filename().string();
        if (!equal_folded(name, target))
            continue;
        std::error_code status_ec;
        const auto st = std::filesystem::status(it->path(), status_ec);
        if (!status_ec &&
            (want_directory ? std::filesystem::is_directory(st) : std::filesystem::is_regular_file(st))) {
            return it->path();
        }
    }
    return {};
}

bool paths_equivalent(const std::filesystem::path &a, const std::filesystem::path &b) {
    std::error_code ec;
    if (std::filesystem::equivalent(a, b, ec) && !ec)
        return true;
    ec.clear();
    const auto ca = std::filesystem::weakly_canonical(a, ec);
    if (ec)
        return false;
    const auto cb = std::filesystem::weakly_canonical(b, ec);
    if (ec)
        return false;
    return ca == cb;
}

} // namespace

std::vector<std::string> missing_required_assets(const std::filesystem::path &dir) {
    std::vector<std::string> missing;
    std::error_code ec;
    if (dir.empty() || !std::filesystem::is_directory(dir, ec) || ec) {
        return {"GEX.exe", "SFX/GEX.SFX", "IDL/GEX000.IDL", "LEV/"};
    }

    if (find_entry_ci(dir, "GEX.exe", false).empty())
        missing.emplace_back("GEX.exe");

    const auto sfx_dir = find_entry_ci(dir, "SFX", true);
    if (sfx_dir.empty() || find_entry_ci(sfx_dir, "GEX.SFX", false).empty())
        missing.emplace_back("SFX/GEX.SFX");

    const auto idl_dir = find_entry_ci(dir, "IDL", true);
    if (idl_dir.empty() || find_entry_ci(idl_dir, "GEX000.IDL", false).empty())
        missing.emplace_back("IDL/GEX000.IDL");

    if (find_entry_ci(dir, "LEV", true).empty())
        missing.emplace_back("LEV/");

    return missing;
}

bool has_required_assets(const std::filesystem::path &dir) {
    return missing_required_assets(dir).empty();
}

std::filesystem::path resolve_asset_source_root(const std::filesystem::path &picked) {
    if (picked.empty())
        return {};
    if (has_required_assets(picked))
        return picked;
    const auto gex_sub = find_entry_ci(picked, "Gex", true);
    if (!gex_sub.empty() && has_required_assets(gex_sub))
        return gex_sub;
    return {};
}

bool copy_assets_to_dir(const std::filesystem::path &source, const std::filesystem::path &dest,
                        std::string *error_out,
                        void (*on_progress)(std::size_t copied_files, std::size_t total_files,
                                            const char *current_file)) {
    if (paths_equivalent(source, dest))
        return true;

    std::error_code ec;
    std::filesystem::create_directories(dest, ec);
    if (ec) {
        if (error_out)
            *error_out = "Could not create asset directory '" + dest.string() + "': " + ec.message();
        return false;
    }

    const auto opts = std::filesystem::directory_options::skip_permission_denied;

    // Pre-count regular files when reporting progress.
    std::size_t total_files = 0;
    if (on_progress) {
        std::filesystem::recursive_directory_iterator count_it(source, opts, ec);
        if (!ec) {
            for (const std::filesystem::recursive_directory_iterator end; count_it != end; count_it.increment(ec)) {
                if (ec) {
                    ec.clear();
                    break;
                }
                std::error_code st_ec;
                if (std::filesystem::is_regular_file(count_it->symlink_status(st_ec)) && !st_ec)
                    ++total_files;
            }
        }
        ec.clear();
    }

    std::filesystem::recursive_directory_iterator it(source, opts, ec);
    if (ec) {
        if (error_out)
            *error_out = "Could not read source folder '" + source.string() + "': " + ec.message();
        return false;
    }

    std::size_t copied_files = 0;
    for (const std::filesystem::recursive_directory_iterator end; it != end; it.increment(ec)) {
        if (ec) {
            if (error_out)
                *error_out = "Error scanning source folder: " + ec.message();
            return false;
        }
        const auto rel = std::filesystem::relative(it->path(), source, ec);
        if (ec || rel.empty()) {
            ec.clear();
            continue;
        }
        const auto target = dest / rel;
        std::error_code status_ec;
        const auto st = it->symlink_status(status_ec);
        if (status_ec)
            continue;

        if (std::filesystem::is_directory(st)) {
            std::filesystem::create_directories(target, ec);
            if (ec) {
                if (error_out)
                    *error_out = "Could not create directory '" + target.string() + "': " + ec.message();
                return false;
            }
        } else if (std::filesystem::is_regular_file(st)) {
            if (target.has_parent_path()) {
                std::filesystem::create_directories(target.parent_path(), ec);
                if (ec) {
                    if (error_out)
                        *error_out = "Could not create directory '" + target.parent_path().string() + "': " +
                                     ec.message();
                    return false;
                }
            }
            // Ensure an existing read-only destination file can be overwritten.
            if (std::filesystem::exists(target, ec) && !ec) {
                std::filesystem::permissions(target, std::filesystem::perms::owner_write,
                                             std::filesystem::perm_options::add, ec);
                ec.clear();
            }
            std::filesystem::copy_file(it->path(), target, std::filesystem::copy_options::overwrite_existing, ec);
            if (ec) {
                if (error_out)
                    *error_out = "Could not copy '" + it->path().string() + "' to '" + target.string() + "': " +
                                 ec.message();
                return false;
            }
            // Make copied files writable (source may be read-only media such as a CD).
            std::filesystem::permissions(target, std::filesystem::perms::owner_write,
                                         std::filesystem::perm_options::add, ec);
            ec.clear();
            ++copied_files;
            if (on_progress) {
                const std::string rel_str = rel.generic_string();
                on_progress(copied_files, total_files, rel_str.c_str());
            }
        }
    }
    return true;
}

bool run_interactive_asset_setup(const std::filesystem::path &dest_dir, std::string *error_out,
                                 const AssetPickerHooks *hooks) {
    const auto show_prompt = hooks && hooks->show_prompt ? hooks->show_prompt : &platform_show_asset_prompt;
    const auto show_error = hooks ? hooks->show_error : &platform_show_asset_error;
    const auto on_progress = hooks ? hooks->on_copy_progress : &default_copy_progress;

    if (!show_prompt(kAssetPromptTitle, kAssetPromptMessage)) {
        if (error_out)
            *error_out = "Asset setup cancelled.";
        return false;
    }

    for (;;) {
        std::filesystem::path picked;
        AssetPickStatus pick_status = AssetPickStatus::Cancelled;
        if (hooks && hooks->pick_folder_ex) {
            pick_status = hooks->pick_folder_ex(kAssetPromptMessage, picked);
        } else if (hooks && hooks->pick_folder) {
            pick_status = hooks->pick_folder(kAssetPromptMessage, picked) ? AssetPickStatus::Selected
                                                                          : AssetPickStatus::Cancelled;
        } else {
            pick_status = platform_pick_asset_folder_ex(kAssetPromptMessage, picked);
        }

        if (pick_status == AssetPickStatus::Unavailable) {
            if (error_out)
                *error_out = kAssetUnavailableMessage;
            if (show_error)
                show_error(kAssetUnavailableTitle, kAssetUnavailableMessage);
            return false;
        }
        if (pick_status == AssetPickStatus::Cancelled) {
            if (error_out)
                *error_out = "Asset setup cancelled.";
            return false;
        }

        const auto source = resolve_asset_source_root(picked);
        if (source.empty()) {
            const auto missing = missing_required_assets(picked);
            std::string msg = "The selected folder is not a valid GEX installation:\n" + picked.string() +
                              "\n\nMissing required files:\n";
            for (const auto &entry : missing)
                msg += "  - " + entry + "\n";
            msg += "\nPlease select the folder containing GEX.exe, SFX, IDL, and LEV.";
            if (show_error)
                show_error(kAssetMissingTitle, msg.c_str());
            continue;
        }
        return copy_assets_to_dir(source, dest_dir, error_out, on_progress);
    }
}

} // namespace gex
