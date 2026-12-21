#include "gex/platform/asset_setup.h"
#include "app_icon_data.h"

#include <SDL.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace gex {

namespace {

enum class ToolStatus {
    Selected,
    Cancelled,
    Unavailable,
};

void append_be32(std::vector<std::uint8_t> &out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xffu));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xffu));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xffu));
    out.push_back(static_cast<std::uint8_t>(v & 0xffu));
}

std::uint32_t crc32_bytes(const std::uint8_t *data, std::size_t len) {
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void append_png_chunk(std::vector<std::uint8_t> &out, const char type[4], const std::vector<std::uint8_t> &payload) {
    append_be32(out, static_cast<std::uint32_t>(payload.size()));
    const std::size_t type_offset = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), payload.begin(), payload.end());
    const std::uint32_t crc = crc32_bytes(&out[type_offset], 4u + payload.size());
    append_be32(out, crc);
}

std::vector<std::uint8_t> encode_app_icon_png() {
    constexpr int size = gex::sdl::kAppIconSize;
    constexpr std::size_t total_pixels = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);
    std::vector<std::uint8_t> rgba(total_pixels * 4u, 0);
    std::size_t src = 0;
    std::size_t dst_pixel = 0;
    const std::size_t rle_size = sizeof(gex::sdl::kAppIconRle);
    while (src < rle_size && dst_pixel < total_pixels) {
        const std::uint8_t ctrl = gex::sdl::kAppIconRle[src++];
        if (ctrl >= 128u) {
            const std::size_t run = static_cast<std::size_t>(ctrl - 127u);
            if (src + 4u > rle_size)
                break;
            const std::uint8_t *px = &gex::sdl::kAppIconRle[src];
            src += 4u;
            for (std::size_t k = 0; k < run && dst_pixel < total_pixels; ++k, ++dst_pixel)
                std::memcpy(&rgba[dst_pixel * 4u], px, 4u);
        } else {
            const std::size_t count = static_cast<std::size_t>(ctrl) + 1u;
            for (std::size_t k = 0; k < count && dst_pixel < total_pixels && src + 4u <= rle_size; ++k, ++dst_pixel) {
                std::memcpy(&rgba[dst_pixel * 4u], &gex::sdl::kAppIconRle[src], 4u);
                src += 4u;
            }
        }
    }

    // Build raw scanlines (filter byte 0 + RGBA row).
    const std::size_t row_bytes = static_cast<std::size_t>(size) * 4u;
    std::vector<std::uint8_t> raw;
    raw.reserve(static_cast<std::size_t>(size) * (1u + row_bytes));
    for (int y = 0; y < size; ++y) {
        raw.push_back(0u);
        const std::uint8_t *row = &rgba[static_cast<std::size_t>(y) * row_bytes];
        raw.insert(raw.end(), row, row + row_bytes);
    }

    // Wrap raw scanlines in an uncompressed zlib stream (stored DEFLATE blocks).
    std::vector<std::uint8_t> zstream;
    zstream.reserve(raw.size() + 32u);
    zstream.push_back(0x78u);
    zstream.push_back(0x01u);

    std::uint32_t adler_s1 = 1u;
    std::uint32_t adler_s2 = 0u;
    for (std::uint8_t b : raw) {
        adler_s1 = (adler_s1 + b) % 65521u;
        adler_s2 = (adler_s2 + adler_s1) % 65521u;
    }

    std::size_t offset = 0;
    while (offset < raw.size()) {
        const std::size_t chunk = std::min<std::size_t>(65535u, raw.size() - offset);
        const bool is_final = (offset + chunk) >= raw.size();
        zstream.push_back(is_final ? 0x01u : 0x00u);
        const std::uint16_t len16 = static_cast<std::uint16_t>(chunk);
        const std::uint16_t nlen16 = static_cast<std::uint16_t>(~len16);
        zstream.push_back(static_cast<std::uint8_t>(len16 & 0xffu));
        zstream.push_back(static_cast<std::uint8_t>((len16 >> 8) & 0xffu));
        zstream.push_back(static_cast<std::uint8_t>(nlen16 & 0xffu));
        zstream.push_back(static_cast<std::uint8_t>((nlen16 >> 8) & 0xffu));
        zstream.insert(zstream.end(), raw.begin() + static_cast<std::ptrdiff_t>(offset),
                       raw.begin() + static_cast<std::ptrdiff_t>(offset + chunk));
        offset += chunk;
    }
    append_be32(zstream, (adler_s2 << 16) | adler_s1);

    std::vector<std::uint8_t> png = {0x89u, 'P', 'N', 'G', 0x0du, 0x0au, 0x1au, 0x0au};
    std::vector<std::uint8_t> ihdr;
    append_be32(ihdr, static_cast<std::uint32_t>(size));
    append_be32(ihdr, static_cast<std::uint32_t>(size));
    ihdr.push_back(8u); // bit depth
    ihdr.push_back(6u); // RGBA
    ihdr.push_back(0u); // compression
    ihdr.push_back(0u); // filter
    ihdr.push_back(0u); // interlace
    append_png_chunk(png, "IHDR", ihdr);
    append_png_chunk(png, "IDAT", zstream);
    append_png_chunk(png, "IEND", {});
    return png;
}

struct DesktopIconAssets {
    std::string png_path;
    std::string icon_name;
    std::string desktop_id;
};

DesktopIconAssets ensure_desktop_icon_assets() {
    std::filesystem::path data_home;
    if (const char *xdg_data = std::getenv("XDG_DATA_HOME"); xdg_data && xdg_data[0] != '\0') {
        data_home = std::filesystem::path(xdg_data);
    } else if (const char *home = std::getenv("HOME"); home && home[0] != '\0') {
        data_home = std::filesystem::path(home) / ".local" / "share";
    } else {
        return {};
    }

    constexpr const char *kAppId = "libregecko-gex";
    const std::filesystem::path icon_dir = data_home / "icons" / "hicolor" / "64x64" / "apps";
    const std::filesystem::path icon_path = icon_dir / (std::string(kAppId) + ".png");

    std::error_code ec;
    std::filesystem::create_directories(icon_dir, ec);
    if (ec)
        return {};

    const auto png = encode_app_icon_png();
    const auto existing_size = std::filesystem::exists(icon_path, ec) && !ec ? std::filesystem::file_size(icon_path, ec)
                                                                             : static_cast<std::uintmax_t>(0);
    if (ec || existing_size != png.size()) {
        std::ofstream out(icon_path, std::ios::binary | std::ios::trunc);
        if (!out)
            return {};
        out.write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
        if (!out)
            return {};
    }

    DesktopIconAssets result;
    result.png_path = icon_path.string();
    result.icon_name = kAppId;

    // On Wayland (especially KDE KWin), taskbar/window icons are resolved from the desktop entry
    // matching xdg_toplevel.app_id (--desktopfile). NoDisplay=true keeps it out of app launchers.
    const std::filesystem::path apps_dir = data_home / "applications";
    ec.clear();
    std::filesystem::create_directories(apps_dir, ec);
    if (!ec) {
        const std::filesystem::path desktop_path = apps_dir / (std::string(kAppId) + ".desktop");
        const std::string desktop_contents =
            "[Desktop Entry]\n"
            "Type=Application\n"
            "Name=Gex\n"
            "Icon=" +
            result.png_path +
            "\n"
            "NoDisplay=true\n";
        bool needs_write = true;
        if (std::filesystem::exists(desktop_path, ec) && !ec) {
            std::ifstream in(desktop_path, std::ios::binary);
            std::string existing((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (existing == desktop_contents)
                needs_write = false;
        }
        if (needs_write) {
            std::ofstream out(desktop_path, std::ios::binary | std::ios::trunc);
            if (out)
                out.write(desktop_contents.data(), static_cast<std::streamsize>(desktop_contents.size()));
        }
        if (std::filesystem::exists(desktop_path, ec) && !ec)
            result.desktop_id = kAppId;
    }

    return result;
}

bool has_gui_display() {
    const char *display = std::getenv("DISPLAY");
    const char *wayland = std::getenv("WAYLAND_DISPLAY");
    return (display && display[0] != '\0') || (wayland && wayland[0] != '\0');
}

bool is_kde_desktop() {
    const char *desktop = std::getenv("XDG_CURRENT_DESKTOP");
    if (!desktop || desktop[0] == '\0')
        return false;
    std::string lower(desktop);
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return lower.find("kde") != std::string::npos;
}

ToolStatus run_tool(const std::vector<std::string> &args, std::string *output_out) {
    int pipe_fds[2] = {-1, -1};
    if (output_out && pipe(pipe_fds) != 0)
        return ToolStatus::Unavailable;

    const pid_t pid = fork();
    if (pid < 0) {
        if (output_out) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
        }
        return ToolStatus::Unavailable;
    }

    if (pid == 0) {
        if (output_out) {
            close(pipe_fds[0]);
            dup2(pipe_fds[1], STDOUT_FILENO);
            close(pipe_fds[1]);
        }

        std::vector<char *> argv;
        argv.reserve(args.size() + 1);
        for (const auto &a : args)
            argv.push_back(const_cast<char *>(a.c_str()));
        argv.push_back(nullptr);

        execvp(argv[0], argv.data());
        _exit(127);
    }

    std::string output;
    if (output_out) {
        close(pipe_fds[1]);
        char buf[512];
        for (;;) {
            const ssize_t n = read(pipe_fds[0], buf, sizeof(buf));
            if (n > 0) {
                output.append(buf, static_cast<std::size_t>(n));
            } else if (n == 0) {
                break;
            } else if (errno != EINTR) {
                break;
            }
        }
        close(pipe_fds[0]);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR)
            return ToolStatus::Unavailable;
    }

    if (!WIFEXITED(status))
        return ToolStatus::Cancelled;
    const int code = WEXITSTATUS(status);
    if (code == 127)
        return ToolStatus::Unavailable;
    if (code != 0)
        return ToolStatus::Cancelled;

    if (output_out) {
        while (!output.empty() && (output.back() == '\n' || output.back() == '\r'))
            output.pop_back();
        if (output.empty())
            return ToolStatus::Cancelled;
        *output_out = std::move(output);
    }
    return ToolStatus::Selected;
}

ToolStatus run_picker_tool(const std::vector<std::string> &args, std::filesystem::path &out_path) {
    std::string output;
    const ToolStatus status = run_tool(args, &output);
    if (status == ToolStatus::Selected)
        out_path = std::filesystem::path(output);
    return status;
}

} // namespace

bool platform_show_asset_prompt(const char *title, const char *message) {
    const std::string caption = title ? title : "Gex";
    const std::string body = message ? message : "";

    if (has_gui_display()) {
        const DesktopIconAssets icon = ensure_desktop_icon_assets();
        std::vector<std::string> kdialog_cmd = {"kdialog"};
        if (!icon.desktop_id.empty()) {
            kdialog_cmd.push_back("--desktopfile");
            kdialog_cmd.push_back(icon.desktop_id);
        }
        if (!icon.icon_name.empty()) {
            kdialog_cmd.push_back("--icon");
            kdialog_cmd.push_back(icon.icon_name);
        }
        kdialog_cmd.insert(kdialog_cmd.end(),
                           {"--title", caption, "--yesno", body, "--yes-label", "OK", "--no-label", "Cancel"});

        std::vector<std::string> yad_cmd = {"yad", "--no-markup", "--title=" + caption, "--text=" + body,
                                            "--button=OK:0", "--button=Cancel:1"};
        if (!icon.desktop_id.empty())
            yad_cmd.push_back("--class=" + icon.desktop_id);
        if (!icon.png_path.empty()) {
            yad_cmd.push_back("--window-icon=" + icon.png_path);
            yad_cmd.push_back("--image=" + icon.png_path);
        }

        std::vector<std::string> zenity_cmd = {"zenity", "--question", "--no-markup", "--title=" + caption,
                                               "--text=" + body, "--ok-label=OK", "--cancel-label=Cancel"};
        if (!icon.icon_name.empty())
            zenity_cmd.push_back("--icon=" + icon.icon_name);

        std::vector<std::vector<std::string>> candidates;
        if (is_kde_desktop()) {
            candidates = {kdialog_cmd, yad_cmd, zenity_cmd};
        } else {
            candidates = {yad_cmd, kdialog_cmd, zenity_cmd};
        }

        for (const auto &cmd : candidates) {
            const ToolStatus result = run_tool(cmd, nullptr);
            if (result == ToolStatus::Selected)
                return true;
            if (result == ToolStatus::Cancelled)
                return false;
        }
    }

    const SDL_MessageBoxButtonData buttons[2] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "OK"},
    };
    SDL_MessageBoxData data{};
    data.flags = SDL_MESSAGEBOX_INFORMATION;
    data.window = nullptr;
    data.title = caption.c_str();
    data.message = body.c_str();
    data.numbuttons = 2;
    data.buttons = buttons;
    data.colorScheme = nullptr;

    int button_id = 0;
    if (SDL_ShowMessageBox(&data, &button_id) != 0)
        return false;
    return button_id == 1;
}

void platform_show_asset_error(const char *title, const char *message) {
    const std::string caption = title ? title : "Gex";
    const std::string body = message ? message : "";

    if (has_gui_display()) {
        const DesktopIconAssets icon = ensure_desktop_icon_assets();
        std::vector<std::string> kdialog_cmd = {"kdialog"};
        if (!icon.desktop_id.empty()) {
            kdialog_cmd.push_back("--desktopfile");
            kdialog_cmd.push_back(icon.desktop_id);
        }
        if (!icon.icon_name.empty()) {
            kdialog_cmd.push_back("--icon");
            kdialog_cmd.push_back(icon.icon_name);
        }
        kdialog_cmd.insert(kdialog_cmd.end(), {"--title", caption, "--error", body});

        std::vector<std::string> yad_cmd = {"yad", "--no-markup", "--image=dialog-error", "--title=" + caption,
                                            "--text=" + body, "--button=OK:0"};
        if (!icon.desktop_id.empty())
            yad_cmd.push_back("--class=" + icon.desktop_id);
        if (!icon.png_path.empty())
            yad_cmd.push_back("--window-icon=" + icon.png_path);

        std::vector<std::string> zenity_cmd = {"zenity", "--error", "--no-markup", "--title=" + caption,
                                               "--text=" + body};

        std::vector<std::vector<std::string>> candidates;
        if (is_kde_desktop()) {
            candidates = {kdialog_cmd, yad_cmd, zenity_cmd};
        } else {
            candidates = {yad_cmd, kdialog_cmd, zenity_cmd};
        }

        for (const auto &cmd : candidates) {
            const ToolStatus result = run_tool(cmd, nullptr);
            if (result != ToolStatus::Unavailable)
                return;
        }
    }

    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, caption.c_str(), body.c_str(), nullptr);
}

AssetPickStatus platform_pick_asset_folder_ex(const char *title, std::filesystem::path &out_path) {
    const std::string prompt = title ? title : "Select the original GEX installation folder";
    const char *home = std::getenv("HOME");
    const std::string start_dir = (home && home[0] != '\0') ? home : "/";
    const DesktopIconAssets icon = ensure_desktop_icon_assets();

    std::vector<std::string> kdialog_cmd = {"kdialog"};
    if (!icon.desktop_id.empty()) {
        kdialog_cmd.push_back("--desktopfile");
        kdialog_cmd.push_back(icon.desktop_id);
    }
    if (!icon.icon_name.empty()) {
        kdialog_cmd.push_back("--icon");
        kdialog_cmd.push_back(icon.icon_name);
    }
    kdialog_cmd.insert(kdialog_cmd.end(), {"--getexistingdirectory", start_dir, "--title", prompt});

    std::vector<std::string> yad_cmd = {"yad", "--file", "--directory", "--filename=" + start_dir + "/",
                                        "--title=" + prompt};
    if (!icon.desktop_id.empty())
        yad_cmd.push_back("--class=" + icon.desktop_id);
    if (!icon.png_path.empty())
        yad_cmd.push_back("--window-icon=" + icon.png_path);

    std::vector<std::string> zenity_cmd = {"zenity", "--file-selection", "--directory", "--title=" + prompt};

    std::vector<std::vector<std::string>> candidates;
    if (is_kde_desktop()) {
        candidates = {kdialog_cmd, yad_cmd, zenity_cmd};
    } else {
        candidates = {yad_cmd, kdialog_cmd, zenity_cmd};
    }

    for (const auto &cmd : candidates) {
        const ToolStatus result = run_picker_tool(cmd, out_path);
        if (result == ToolStatus::Selected)
            return AssetPickStatus::Selected;
        if (result == ToolStatus::Cancelled)
            return AssetPickStatus::Cancelled;
    }
    return AssetPickStatus::Unavailable;
}

bool platform_pick_asset_folder(const char *title, std::filesystem::path &out_path) {
    return platform_pick_asset_folder_ex(title, out_path) == AssetPickStatus::Selected;
}

} // namespace gex
