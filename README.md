# LibreGecko

LibreGecko is a self-contained C++17 source port of Gex (Windows 95), organized into clean domain modules with native typed structs, zero MSVC ABI shims, and no external decomp-checkout dependency.

## Directory Layout

- `include/gex/` — Shared types (`types.h`), engine headers (`engine/`), game headers (`game/`), and platform headers (`platform/`).
- `src/engine/` — Architecture-independent runtime (`archive/`, `audio/`, `glob/`, `math/`, `render/`, `render/software/`, `script/`).
- `src/game/` — Decompiled game logic organized by domain (`collision/`, `core/`, `input/`, `level/`, `objects/`, `player/`, `ui/`).
- `src/platform/` — Host connectors for Linux/SDL2 (`sdl2/`), Windows/Win32 (`win32/`), UWP (`uwp/`), macOS (`macos/`), Android (`android/`), Dreamcast (`dreamcast/`), headless operation (`null/`), and archived legacy Win32 UI/DirectDraw routines (`win32/legacy/`).
- `tools/` — Runtime table loader generator (`generate_runtime_table.py`, `functions.tsv`, `audit.py`) so no copyrighted retail tables are committed or embedded in compiled binaries.
- `tests/` — Unit, native-component (ASan+UBSan), and headless retail boot fixtures.
- `docs/` — Project documentation.

## Quick Start

```sh
cmake --preset linux-native
cmake --build --preset linux-native
ctest --preset linux-native
```

## Documentation

- [Building & Running](docs/building.md) — Prerequisites, backend options, CMake presets, runtime asset setup, and launching `Gex`.
- [Architecture & Portability](docs/architecture.md) — Platform/engine boundaries, native-width & alignment portability notes, remaining legacy areas, and snapshot substitutions.
- [Testing & Verification](docs/testing.md) — Native component checks, retail resource/terrain/input/sound/boot fixtures, and silent/headless test setup.

## Third-Party Software & Licenses

### Libraries & Platform Dependencies

| Software | Purpose | License |
| --- | --- | --- |
| [SDL2](https://www.libsdl.org/) | Windowing, 2D rendering, audio, and input (Linux, Windows, macOS, Android, WebAssembly; cloned separately into `third_party/SDL2` for source builds) | zlib License |
| [FFmpeg](https://ffmpeg.org/) (`libavformat`, `libavcodec`, `libswscale`, `libswresample`, `libavutil`) | Optional static FMV playback (Linux, Windows, UWP, macOS, Android, WebAssembly) | LGPLv2.1-or-later (or GPLv2-or-later depending on build configuration) |
| [libmpeg2](https://libmpeg2.sourceforge.net/) | MPEG-1/MPEG-2 FMV video decoding on Sega Dreamcast (vendored in `third_party/libmpeg2`) | GPLv2-or-later |
| [KallistiOS (KOS)](https://github.com/KallistiOS/KallistiOS) | Sega Dreamcast platform SDK and toolchain | KOS License (BSD-like) |
| [Emscripten](https://emscripten.org/) | C++ to WebAssembly compiler and runtime for the Web build | MIT / University of Illinois/NCSA Open Source License |
| [X11 (libX11)](https://www.x.org/) | Native Linux display integration | MIT License |
| [RadialGamePad](https://github.com/Swordfish90/RadialGamePad) | Virtual touch gamepad overlay on Android | GPLv3 |
| [AndroidX](https://developer.android.com/jetpack/androidx) (`appcompat`, `activity-ktx`, `documentfile`, `lifecycle-runtime-ktx`, `core-ktx`) | Android UI, lifecycle, and storage framework libraries | Apache License 2.0 |
| [kotlinx.coroutines](https://github.com/Kotlin/kotlinx.coroutines) (`kotlinx-coroutines-android`) | Asynchronous UI and asset-setup tasks on Android | Apache License 2.0 |

### Embedded Scaling & Filtering Algorithms (`src/platform/pixel_scaler.cpp`)

| Algorithm | Purpose | License |
| --- | --- | --- |
| Scale2x / EPX (Eric Johnston & Andrea Mazzoleni; rules adapted from the [MMPX](https://jcgt.org/published/0010/02/04/) C++ supplement by Morgan McGuire & Mara Gagiu) | 2× pixel-art upscaling filter | MIT License |
| 2xSaI (Derek Liauw Kie Fa) | 2× pixel-art upscaling filter | GPLv2-or-later |
| xBRZ 2x (adapted from DeSmuME / libretro `xbrz-freescale`, with Hyllian's xBR texel mapping) | 2× pixel-art upscaling filter | GPLv2-or-later (xBR texel mapping: MIT License) |
| Super-xBR 2x (Hyllian) | 2× pixel-art upscaling filter | MIT License |
| `bilateral-2p` (guest(r), ported from [libretro/slang-shaders](https://github.com/libretro/slang-shaders)) | 2-pass Smart Bilateral debanding filter | GPLv2-or-later |

## License

This project is licensed under the **GNU General Public License v2.0 or later** (`GPL-2.0-or-later`); see [COPYING](COPYING) for the full license text.

Builds that combine GPLv3 or Apache 2.0 components (such as the Android build, which links RadialGamePad, AndroidX, and `kotlinx.coroutines`) are distributed under the **GNU General Public License v3.0 or later** (`GPL-3.0-or-later`).


