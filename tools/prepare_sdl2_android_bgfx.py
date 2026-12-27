import argparse
import re
from pathlib import Path


def prepare(source_root, output_dir):
    source = (source_root / "src/core/android/SDL_android.c").read_text()
    replacements = {
        "if (data->egl_surface == EGL_NO_SURFACE) {":
            "if (data->egl_surface == EGL_NO_SURFACE && !SDL_IsVideoContextExternal()) {",
    }
    for old, new in replacements.items():
        if source.count(old) != 1:
            raise ValueError(f"Unsupported SDL2 Android source: expected one occurrence of {old!r}")
        source = source.replace(old, new, 1)
    notice = "/* LibreGecko adaptation: honor external Android graphics ownership; original SDL license follows. */\n"
    output_dir.mkdir(parents=True, exist_ok=True)
    (output_dir / "SDL_android.c").write_text(notice + source)
    events = (source_root / "src/video/android/SDL_androidevents.c").read_text()
    for old, new in (
        ("if (!isContextExternal) {", "if (Android_Window) {"),
        ("if (!isContextExternal && !SDL_HasEvent(SDL_QUIT)) {",
         "if (Android_Window && !SDL_HasEvent(SDL_QUIT)) {"),
    ):
        if events.count(old) != 2:
            raise ValueError(f"Unsupported SDL2 Android event source: expected two occurrences of {old!r}")
        events = events.replace(old, new)
    for operation, value in (("backup", 1), ("restore", 0)):
        pattern = rf"(?m)^( +)android_egl_context_{operation}\(Android_Window\);$"

        def replace(match):
            indent = match.group(1)
            return (
                f"{indent}if (isContextExternal) {{\n"
                f"{indent}    ((SDL_WindowData *)Android_Window->driverdata)->backup_done = {value};\n"
                f"{indent}}} else {{\n"
                f"{indent}    android_egl_context_{operation}(Android_Window);\n"
                f"{indent}}}"
            )

        events, count = re.subn(pattern, replace, events)
        if count != 2:
            raise ValueError(f"Unsupported SDL2 Android event source: expected two {operation} calls")
    (output_dir / "SDL_androidevents.c").write_text(notice + events)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    prepare(args.source_root, args.output_dir)


if __name__ == "__main__":
    main()
