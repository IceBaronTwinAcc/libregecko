#include "gex/platform/asset_setup.h"

#include <SDL.h>

#include <cerrno>
#include <cstdlib>
#include <cstring>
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

ToolStatus run_picker_tool(const std::vector<std::string> &args, std::filesystem::path &out_path) {
    int pipe_fds[2];
    if (pipe(pipe_fds) != 0)
        return ToolStatus::Unavailable;

    const pid_t pid = fork();
    if (pid < 0) {
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        return ToolStatus::Unavailable;
    }

    if (pid == 0) {
        close(pipe_fds[0]);
        dup2(pipe_fds[1], STDOUT_FILENO);
        close(pipe_fds[1]);

        std::vector<char *> argv;
        argv.reserve(args.size() + 1);
        for (const auto &a : args)
            argv.push_back(const_cast<char *>(a.c_str()));
        argv.push_back(nullptr);

        execvp(argv[0], argv.data());
        _exit(127);
    }

    close(pipe_fds[1]);
    std::string output;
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

    while (!output.empty() && (output.back() == '\n' || output.back() == '\r'))
        output.pop_back();
    if (output.empty())
        return ToolStatus::Cancelled;

    out_path = std::filesystem::path(output);
    return ToolStatus::Selected;
}

} // namespace

bool platform_show_asset_prompt(const char *title, const char *message) {
    const SDL_MessageBoxButtonData buttons[2] = {
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Cancel"},
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "OK"},
    };
    SDL_MessageBoxData data{};
    data.flags = SDL_MESSAGEBOX_INFORMATION;
    data.window = nullptr;
    data.title = title ? title : "Gex";
    data.message = message ? message : "";
    data.numbuttons = 2;
    data.buttons = buttons;
    data.colorScheme = nullptr;

    int button_id = 0;
    if (SDL_ShowMessageBox(&data, &button_id) != 0)
        return false;
    return button_id == 1;
}

void platform_show_asset_error(const char *title, const char *message) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title ? title : "Gex", message ? message : "", nullptr);
}

AssetPickStatus platform_pick_asset_folder_ex(const char *title, std::filesystem::path &out_path) {
    const std::string prompt = title ? title : "Select the original GEX installation folder";
    const char *home = std::getenv("HOME");
    const std::string start_dir = (home && home[0] != '\0') ? home : "/";

    const std::vector<std::vector<std::string>> candidates = {
        {"zenity", "--file-selection", "--directory", "--title=" + prompt},
        {"kdialog", "--getexistingdirectory", start_dir, "--title", prompt},
        {"yad", "--file", "--directory", "--title=" + prompt},
    };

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
