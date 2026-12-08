# Building & Running LibreGecko

No retail game files or extracted data tables are required to build LibreGecko. Compiled binaries contain zero retail game data; all retail tables, strings, and level metadata are loaded directly from the user's own copy of `GEX.exe` at runtime.

## Prerequisites

- **Common:** CMake 3.25+, Ninja (recommended), Python 3 (generates the runtime symbol lookup table from `tools/functions.tsv`).
- **Linux (SDL2 backend):** Clang or GCC, SDL2, X11, and optionally `zenity`, `kdialog`, or `yad` for the first-launch folder picker. (For `linux-alignment`, 32-bit multilib is also required.)
- **Windows (MinGW):** i686 MinGW cross-compiler (`cmake/mingw-x86.cmake`).
- **Windows / Xbox (UWP):** LLVM-MinGW x86_64 toolchain targeting UWP (`-DGEX_PLATFORM_BACKEND=UWP`).
- **macOS:** Xcode Command Line Tools and SDL2.
- **Android:** Android SDK (API 36), NDK `27.2.12479018`, and Gradle (`android/`).
- **WebAssembly:** Emscripten SDK (`emcmake cmake`).
- **Dreamcast:** KallistiOS (KOS) toolchain (`/opt/toolchains/dc/kos`).

## Backend Configuration

- **`GEX_PLATFORM_BACKEND`** selects `AUTO`, `SDL2`, `WIN32`, `UWP`, `DREAMCAST`, or `NULL`:
  - `AUTO` selects `WIN32` with MinGW and `SDL2` otherwise.
  - `NULL` discards video frames and PCM output while advancing playback, with no SDL2, X11, or Win32 dependencies.
- **`GEX_RENDERER_BACKEND`** is independent of `GEX_PLATFORM_BACKEND`:
  - `SOFTWARE` (default) links the built-in software rasterizer (with optional pixel scalers and `bilateral-2p` debanding).
  - `CUSTOM` omits the software rasterizer; the platform must bind a custom `gex::RendererBackend` (used by Dreamcast PVR).
- **`GEX_ENABLE_FFMPEG`** enables static/system FFmpeg for intro and level FMV playback when available (`OFF` on Android, WebAssembly, and Dreamcast).

## Building

### Desktop & Headless (CMake Presets)

```sh
# 64-bit native Linux (SDL2)
cmake --preset linux-native
cmake --build --preset linux-native
SDL_AUDIODRIVER=dummy ctest --preset linux-native

# Linux headless backend (no SDL2 or X11)
cmake --preset linux-null
cmake --build --preset linux-null
SDL_AUDIODRIVER=dummy ctest --preset linux-null

# 32-bit Linux with alignment sanitizer
cmake --preset linux-alignment
cmake --build --preset linux-alignment
SDL_AUDIODRIVER=dummy ctest --preset linux-alignment

# 32-bit Windows cross-build (i686 MinGW)
cmake --preset mingw
cmake --build --preset mingw
```

### Other Platforms

```sh
# WebAssembly (Emscripten)
emcmake cmake -S . -B build/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/wasm

# Android APK (arm64-v8a + armeabi-v7a)
cd android && ./gradlew assembleRelease

# Dreamcast (KallistiOS)
cmake --preset dreamcast
cmake --build --preset dreamcast
```

## Required Retail Game Files

Supply your own legal copy of the Windows 95 retail version of **GEX**. The required files/directories are:

- `GEX.exe` (retail executable — read at runtime for metadata and tables; never executed)
- `SFX/GEX.SFX`
- `IDL/GEX000.IDL`
- `LEV/`
- `MUS/` (optional, for music)
- `MOV/` (optional, for FMV cutscenes)

## Running `Gex`

### First-Launch Automatic Setup

Simply run `gex` on Linux (or `Gex.exe` on Windows / `Gex` on macOS). If game assets are not yet present, the launcher prompts you to select your original Gex installation folder, validates the required files (reporting any missing entries), and copies them into the local asset directory:

```sh
./build/linux-native/gex
```

On Linux, the native folder picker uses `zenity`, `kdialog`, or `yad`. If none of those are installed, pass `--assets-dir` directly.

### Explicit Asset Directory

You can point directly to an existing retail Gex folder without copying:

```sh
./build/linux-native/gex --assets-dir /path/to/Gex
```

### Headless Retail Boot Test

To verify title-to-hub boot against a local retail `GEX.exe` without audio output:

```sh
cd /path/to/Gex
SDL_AUDIODRIVER=dummy /path/to/build/linux-native/gex_boot_test ./GEX.exe --silent
```

### Default Desktop Controls

| Action | Key |
| ------ | --- |
| Move | Arrow keys |
| Jump | `X` |
| Whip | `Z` |
| Lash | `C` |
| Run | `V` |
| Pause / Options | `Esc` / `Enter` |

Gamepads are also supported via SDL2 GameController / XInput / Dreamcast Maple.

