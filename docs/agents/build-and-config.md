# Guide: Build System & Configuration

Read this when editing `CMakeLists.txt`, `CMakePresets.json`, `cmake/*.cmake`, `android/app/build.gradle.kts`, or diagnosing build/link errors.

## Start From a Fresh Build Directory

Use [Building & Running](../building.md#building) for setup commands, including the
SDL2 source checkout for Android/macOS and the libmpeg2 submodule for Dreamcast.
From the repository root, start with the `linux-null` preset to build and
test the core without SDL2 or X11. Use the
[configure/build/test sequence](debugging-and-testing.md#test-suites), not
configure alone. For another target, configure with its own preset or
toolchain before building. Do not reuse caches across toolchains.
If configure fails, check the first error for missing tools, source trees, or
SDKs before changing application code.

## Core CMake Options

- `GEX_PLATFORM_BACKEND`: `AUTO` | `SDL2` | `UWP` | `DREAMCAST` | `WII` | `GAMECUBE` | `NULL`.
- `GEX_RENDERER_BACKEND`: `SOFTWARE` by default, `CUSTOM` by default on Dreamcast.
- `GEX_ENABLE_FFMPEG`: controls FFmpeg on Linux/SDL2, Win32, UWP, and macOS. Android and Emscripten detect it regardless of that option. In either case, all five static archives (`libavformat.a`, `libavcodec.a`, `libswscale.a`, `libswresample.a`, `libavutil.a`) must exist under the target-specific prefix. Check the configure log and the relevant branch of `CMakeLists.txt`. Dreamcast uses libmpeg2; `NULL` uses neither.
- `GEX_WASM_THREADS`: on by default for Emscripten. Build `OFF` in a separate directory for the browser fallback. Each variant needs matching FFmpeg archives when FMV playback is included.
- `BUILD_TESTING`: enabled by the Linux and MinGW presets; disabled by the Dreamcast preset and Android Gradle config. Pass `-DBUILD_TESTING=OFF` for UWP and WebAssembly artifact builds.

## Presets (`CMakePresets.json`)

| Preset | Purpose |
| --- | --- |
| `linux-native` | 64-bit Linux SDL2 + Clang + `-fsanitize=alignment` (primary dev build). |
| `linux-null` | 64-bit Linux headless `NULL` backend + `-fsanitize=alignment` (no SDL2/X11). |
| `linux-alignment` | 32-bit Linux (`-m32 -fsanitize=alignment`). |
| `mingw` | 64-bit Windows cross-build (`cmake/mingw-x64.cmake`). |
| `dreamcast` | Sega Dreamcast (`DREAMCAST` + `CUSTOM` renderer, KOS toolchain). |
| `wii` | Nintendo Wii (`WII` + `SOFTWARE` renderer, official devkitPro toolchain, RelWithDebInfo). |
| `gamecube` | Experimental Nintendo GameCube (`GAMECUBE` + `SOFTWARE`, shared libogc PAL). |
| `wiiu` | Experimental native Wii U (`SDL2` + `SOFTWARE`, official wut/SDL2 toolchain). |

Non-preset build directory names are conventions, not presets. For staging and
testing final artifacts, see [Packaging & Release](release-and-packaging.md).

## Target Names vs Output Names

- CMake target `gex_desktop` → outputs `gex` on Linux, `Gex.exe` on Windows, `Gex` on macOS.
- CMake target `gex_uwp` → outputs `Gex.exe` (referenced by `uwp/AppxManifest.xml`).
- CMake target `gex_web` → outputs `gex_web_threaded.js` + `.wasm` by default, or `gex_web.js` + `.wasm` with `GEX_WASM_THREADS=OFF`.
- CMake target `gex_dc` → outputs `gex_dc.elf`.
- CMake target `gex_wii` → outputs `Gex.elf` and `boot.dol` through `ogc_create_dol`.
- CMake target `main` (Android) → outputs `libmain.so`.

## Build Pitfalls (Do Not Break These)

1. **No retail `.bin` options:** Never reintroduce `GEX_*` build-time `.bin` cache variables. `CMakeLists.txt` runs `tools/generate_runtime_table.py --runtime-loader` at configure time to generate `portable/retail_tables_runtime.cpp` with zero retail bytes.
2. **Apple Mach-O data sections:** Preserve the `NOT APPLE` guard on `gex_recovered`. Adding `-fdata-sections` or `-Wl,-dead_strip` to that target can break the generated retail spans. This is not a ban on those flags for unrelated targets.
3. **Dreamcast RAM/I-cache flags:** Keep `-Os -fno-lto ...` on `gex_recovered` for `DREAMCAST` (~1 MB RAM savings and SH-4 8 KB I-cache locality).
4. **UWP test targets:** Only build `--target gex_uwp` in `build/uwp-x64`; unit test executables do not link UWP CoreWindow entrypoints (`src/platform/uwp/main.cpp`).
5. **Library link order:** Static circular references between `gex_recovered`, `gex_platform`, and `gex_renderer_software` are intentional on GNU/LLD linkers; preserve the target link order.
6. **Artifact staging:** Keep all build outputs, temporary test files, and packaged images inside `build/` or `bin/` — never in `/tmp`.
