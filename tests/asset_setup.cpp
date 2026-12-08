#include "gex/platform/asset_setup.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

void check(bool condition, const char *expr, int line) {
    if (!condition) {
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, line, expr);
        std::exit(1);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void write_file(const std::filesystem::path &path, const std::string &content) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    CHECK(out.is_open());
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    CHECK(out.good());
}

void create_fake_retail_tree(const std::filesystem::path &root) {
    write_file(root / "GEX.exe", "MZfake");
    write_file(root / "sfx" / "gex.sfx", "SFXDATA");
    write_file(root / "IDL" / "GEX000.IDL", "IDLDATA");
    write_file(root / "LEV" / "GEX000.LEV", "LEVDATA");
    write_file(root / "MUS" / "GEX126.MUS", "MUSDATA");
}

struct MockPickerState {
    bool prompt_accept = true;
    int prompt_calls = 0;
    std::string last_prompt_title;
    std::string last_prompt_message;
    std::vector<std::filesystem::path> picks;
    std::size_t pick_index = 0;
    int pick_calls = 0;
    bool picker_unavailable = false;
    int error_calls = 0;
    std::string last_error_title;
    std::string last_error_message;
    std::size_t progress_calls = 0;
    std::size_t last_copied = 0;
    std::size_t last_total = 0;
};

MockPickerState *g_mock = nullptr;

bool mock_show_prompt(const char *title, const char *message) {
    ++g_mock->prompt_calls;
    g_mock->last_prompt_title = title ? title : "";
    g_mock->last_prompt_message = message ? message : "";
    return g_mock->prompt_accept;
}

void mock_show_error(const char *title, const char *message) {
    ++g_mock->error_calls;
    g_mock->last_error_title = title ? title : "";
    g_mock->last_error_message = message ? message : "";
}

bool mock_pick_folder(const char *, std::filesystem::path &out_path) {
    ++g_mock->pick_calls;
    if (g_mock->pick_index >= g_mock->picks.size())
        return false;
    out_path = g_mock->picks[g_mock->pick_index++];
    return true;
}

gex::AssetPickStatus mock_pick_folder_ex(const char *, std::filesystem::path &out_path) {
    ++g_mock->pick_calls;
    if (g_mock->picker_unavailable)
        return gex::AssetPickStatus::Unavailable;
    if (g_mock->pick_index >= g_mock->picks.size())
        return gex::AssetPickStatus::Cancelled;
    out_path = g_mock->picks[g_mock->pick_index++];
    return gex::AssetPickStatus::Selected;
}

void mock_copy_progress(std::size_t copied, std::size_t total, const char *) {
    ++g_mock->progress_calls;
    g_mock->last_copied = copied;
    g_mock->last_total = total;
}

} // namespace

int main() {
    const auto base = std::filesystem::current_path() / "asset_setup_test_work";
    std::error_code ec;
    std::filesystem::remove_all(base, ec);
    std::filesystem::create_directories(base);

    const auto empty_dir = base / "empty";
    const auto partial_dir = base / "partial";
    const auto valid_parent = base / "retail_wrapper";
    const auto valid_dir = valid_parent / "Gex";
    const auto dest_dir = base / "dest_gex";

    std::filesystem::create_directories(empty_dir);
    write_file(partial_dir / "GEX.exe", "MZfake");
    create_fake_retail_tree(valid_dir);

    CHECK(!gex::has_required_assets(empty_dir));
    CHECK(!gex::has_required_assets(partial_dir));
    CHECK(gex::has_required_assets(valid_dir));
    CHECK(gex::missing_required_assets(empty_dir).size() == 4);
    CHECK(gex::missing_required_assets(partial_dir).size() == 3);
    CHECK(gex::missing_required_assets(valid_dir).empty());
    CHECK(gex::resolve_asset_source_root(empty_dir).empty());
    CHECK(gex::resolve_asset_source_root(valid_dir) == valid_dir);
    CHECK(gex::resolve_asset_source_root(valid_parent) == valid_dir);

    const gex::AssetPickerHooks hooks{&mock_show_prompt, &mock_pick_folder, &mock_show_error, nullptr,
                                      &mock_copy_progress};

    // 1. User cancels initial popup -> picker is never opened.
    {
        MockPickerState state;
        state.prompt_accept = false;
        g_mock = &state;
        std::string err;
        CHECK(!gex::run_interactive_asset_setup(dest_dir, &err, &hooks));
        CHECK(state.prompt_calls == 1);
        CHECK(state.last_prompt_message == "Select the original Gex installation folder");
        CHECK(state.pick_calls == 0);
        CHECK(state.error_calls == 0);
    }

    // 2. User picks two invalid folders, then a valid wrapper folder -> error shown for each, then copies with progress.
    {
        MockPickerState state;
        state.prompt_accept = true;
        state.picks = {empty_dir, partial_dir, valid_parent};
        g_mock = &state;
        std::string err;
        CHECK(gex::run_interactive_asset_setup(dest_dir, &err, &hooks));
        CHECK(state.prompt_calls == 1);
        CHECK(state.pick_calls == 3);
        CHECK(state.error_calls == 2);
        CHECK(state.last_error_message.find("SFX/GEX.SFX") != std::string::npos);
        CHECK(state.last_error_message.find("GEX.exe") == std::string::npos ||
              state.last_error_message.find("  - GEX.exe") == std::string::npos);
        CHECK(state.progress_calls == 5);
        CHECK(state.last_copied == 5);
        CHECK(state.last_total == 5);
        CHECK(gex::has_required_assets(dest_dir));
        CHECK(std::filesystem::is_regular_file(dest_dir / "MUS" / "GEX126.MUS"));
    }

    // 3. User picks invalid folder then cancels picker -> exits cleanly.
    {
        MockPickerState state;
        state.prompt_accept = true;
        state.picks = {empty_dir};
        g_mock = &state;
        std::string err;
        CHECK(!gex::run_interactive_asset_setup(dest_dir, &err, &hooks));
        CHECK(state.prompt_calls == 1);
        CHECK(state.pick_calls == 2);
        CHECK(state.error_calls == 1);
        CHECK(state.last_error_message.find("  - GEX.exe") != std::string::npos);
    }

    // 4. Native picker unavailable -> reports actionable error instead of "cancelled".
    {
        const gex::AssetPickerHooks ex_hooks{&mock_show_prompt, nullptr, &mock_show_error, &mock_pick_folder_ex,
                                             nullptr};
        MockPickerState state;
        state.prompt_accept = true;
        state.picker_unavailable = true;
        g_mock = &state;
        std::string err;
        CHECK(!gex::run_interactive_asset_setup(dest_dir, &err, &ex_hooks));
        CHECK(state.error_calls == 1);
        CHECK(err.find("--assets-dir") != std::string::npos);
        CHECK(state.last_error_message.find("zenity") != std::string::npos);
    }

    std::filesystem::remove_all(base, ec);
    return 0;
}
