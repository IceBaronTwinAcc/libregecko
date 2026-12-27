import argparse
from pathlib import Path


def replace_once(source, old, new):
    if source.count(old) != 1:
        raise ValueError(f"Unsupported SDL2 WinRT source: expected one occurrence of {old.splitlines()[0]!r}")
    return source.replace(old, new, 1)


def prepare(source_root, output_dir):
    app = (source_root / "src/core/winrt/SDL_winrtapp_direct3d.cpp").read_text()
    video = (source_root / "src/video/winrt/SDL_winrtvideo.cpp").read_text()
    audio = (source_root / "src/audio/wasapi/SDL_wasapi_winrt.cpp").read_text()
    app = replace_once(app, '#include "SDL_main.h"', '#include "SDL_main.h"\n#include "SDL_system.h"')
    app = replace_once(
        app, "SDL_WinRTApp ^ SDL_WinRTGlobalApp = nullptr;",
        """SDL_WinRTApp ^ SDL_WinRTGlobalApp = nullptr;
static bool WINRT_XboxWindowActive = true;

bool WINRT_IsXboxWindowActive()
{
    return WINRT_XboxWindowActive;
}""",
    )
    app = replace_once(
        app,
        """    CoreApplication::Exiting +=
        ref new EventHandler<Platform::Object ^>(this, &SDL_WinRTApp::OnExiting);""",
        """    if (SDL_WinRTGetDeviceFamily() != SDL_WINRT_DEVICEFAMILY_XBOX) {
        CoreApplication::Exiting +=
            ref new EventHandler<Platform::Object ^>(this, &SDL_WinRTApp::OnExiting);
    }""",
    )
    app = replace_once(
        app,
        """    Windows::Gaming::Input::Gamepad::GamepadAdded +=
        ref new Windows::Foundation::EventHandler<Windows::Gaming::Input::Gamepad ^>(
            this, &SDL_WinRTApp::OnGamepadAdded);""",
        """    try {
        Windows::Gaming::Input::Gamepad::GamepadAdded +=
            ref new Windows::Foundation::EventHandler<Windows::Gaming::Input::Gamepad ^>(
                this, &SDL_WinRTApp::OnGamepadAdded);
    } catch (Platform::Exception ^error) {
        if (SDL_WinRTGetDeviceFamily() != SDL_WINRT_DEVICEFAMILY_XBOX || error->HResult != E_NOINTERFACE) {
            throw;
        }
    }""",
    )
    app = replace_once(
        app,
        '    sender->CustomProperties->Insert("SDLHelperWindowActivationState", args->WindowActivationState);',
        """    if (SDL_WinRTGetDeviceFamily() == SDL_WINRT_DEVICEFAMILY_XBOX) {
        WINRT_XboxWindowActive = args->WindowActivationState != CoreWindowActivationState::Deactivated;
    } else {
        sender->CustomProperties->Insert("SDLHelperWindowActivationState", args->WindowActivationState);
    }""",
    )
    video = replace_once(
        video, "static bool WINRT_IsCoreWindowActive(CoreWindow ^ coreWindow)\n{",
        """static bool WINRT_IsCoreWindowActive(CoreWindow ^ coreWindow)
{
    if (SDL_WinRTGetDeviceFamily() == SDL_WINRT_DEVICEFAMILY_XBOX) {
        extern bool WINRT_IsXboxWindowActive();
        return WINRT_IsXboxWindowActive();
    }""",
    )
    audio = replace_once(audio, '#include "SDL_audio.h"', '#include "SDL_audio.h"\n#include "SDL_system.h"')
    audio = replace_once(
        audio, "void WASAPI_EnumerateEndpoints(void)\n{",
        """void WASAPI_EnumerateEndpoints(void)
{
    /* Xbox does not support DeviceWatcher; default WASAPI activation needs no enumeration. */
    if (SDL_WinRTGetDeviceFamily() == SDL_WINRT_DEVICEFAMILY_XBOX) {
        return;
    }""",
    )
    notice = "/* LibreGecko adaptation: Xbox WinRT compatibility; original SDL license follows. */\n"
    output_dir.mkdir(parents=True, exist_ok=True)
    (output_dir / "SDL_winrtapp_direct3d.cpp").write_text(notice + app)
    (output_dir / "SDL_winrtvideo.cpp").write_text(notice + video)
    (output_dir / "SDL_wasapi_winrt.cpp").write_text(notice + audio)


def main():
    parser = argparse.ArgumentParser(description="Stage Xbox-compatible SDL2 WinRT sources without modifying SDL2.")
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    try:
        prepare(args.source_root, args.output_dir)
    except (OSError, ValueError) as error:
        parser.exit(1, str(error) + "\n")


if __name__ == "__main__":
    main()
