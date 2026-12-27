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
- `GEX_RENDERER_BACKEND`: `BGFX` by default when `GEX_ENABLE_BGFX=ON`, otherwise `SOFTWARE`; Dreamcast defaults to `CUSTOM`. Explicit `SOFTWARE` caches retain their initial software preference. bgfx-enabled builds expose the next-launch native API preference in the Video tab, including Software.
- `GEX_ENABLE_BGFX`: optional desktop/UWP/Android/WebAssembly renderer. Pinned runtime dependencies and embedded shader generation live in `cmake/bgfx*.cmake`; `cmake/bgfx-host` builds native shader tools for cross-compilation. Keep dependency C++20 requirements isolated from the C++17 core. See [bgfx configuration and verification](../building.md#optional-bgfx-renderer).
- `GEX_ENABLE_FFMPEG`: controls FFmpeg on Linux/SDL2, Windows, UWP, and macOS. Android and Emscripten detect it regardless of that option. All five target-specific static archives must exist. MSVC accepts COFF `lib*.a` or `*.lib`; build desktop `/MT` and UWP `/MD` separately with `tools/build_windows_ffmpeg.sh`. Dreamcast uses libmpeg2; `NULL` uses neither.
- `GEX_WASM_THREADS`: on by default for Emscripten. Build `OFF` in a separate directory for the browser fallback. Each variant needs matching FFmpeg archives when FMV playback is included.
- `BUILD_TESTING`: enabled by the Linux and MinGW presets; disabled by the Dreamcast preset and Android Gradle config. Pass `-DBUILD_TESTING=OFF` for UWP and WebAssembly artifact builds.

## Presets (`CMakePresets.json`)

| Preset | Purpose |
| --- | --- |
| `linux-native` | 64-bit Linux SDL2 + Clang + `-fsanitize=alignment` (primary dev build). |
| `linux-null` | 64-bit Linux headless `NULL` backend + `-fsanitize=alignment` (no SDL2/X11). |
| `linux-alignment` | 32-bit Linux (`-m32 -fsanitize=alignment`). |
| `msvc` / `msvc-release` | Windows x64 SDL2 with MSVC and static CRT; test-enabled / artifact-only. |
| `uwp` | WindowsStore x64 with MSVC, SDL2 WinRT, and dynamic CRT. |
| `mingw` | Retained alternative Windows cross-build (`cmake/mingw-x64.cmake`). |
| `dreamcast` | Sega Dreamcast (`DREAMCAST` + `CUSTOM` renderer, KOS toolchain). |
| `wii` | Nintendo Wii (`WII` + `SOFTWARE` renderer, official devkitPro toolchain, RelWithDebInfo). |
| `gamecube` | Experimental Nintendo GameCube (`GAMECUBE` + `SOFTWARE`, shared libogc PAL). |
| `wiiu` | Experimental native Wii U (`SDL2` + `SOFTWARE`, official wut/SDL2 toolchain). |

Non-preset build directory names are conventions, not presets. For staging and
testing final artifacts, see [Packaging & Release](release-and-packaging.md).

## Target Names vs Output Names

- CMake target `gex_desktop` → outputs `gex` on Linux, `Gex.exe` on Windows, `Gex` on macOS.
- CMake target `gex_uwp` → outputs `Gex.exe` (referenced by `uwp/AppxManifest.xml`).
- CMake target `uwp-package` → builds `gex_uwp`, packs and checks an unsigned Appx with native openappx under `bin/UWP/<configuration>/`. FFmpeg-enabled packages require `GEX_UWP_FFMPEG_LICENSE`; no signing/deployment occurs.
- CMake target `uwp-sign` → packs, signs and verifies with the existing `bin/Xbox/GexDev.{pfx,cer}` development certificate using native osslsigncode. Configure `GEX_UWP_SIGNING_PFX` / `GEX_UWP_SIGNING_CERT` to override the files; passwords stay in `GEX_UWP_PFX_PASSWORD`, not CMake or command arguments.
- CMake target `gex_web` → outputs `gex_web_threaded.js` + `.wasm` by default, or `gex_web.js` + `.wasm` with `GEX_WASM_THREADS=OFF`.
- CMake target `gex_dc` → outputs `gex_dc.elf`.
- CMake target `gex_wii` → outputs `Gex.elf` and `boot.dol` through `ogc_create_dol`.
- CMake target `gex_wiiu` → outputs `Gex.elf` and `Gex.rpx` under `build/wiiu`;
  `gex_wiiu_wuhb` packages `bin/WiiU/<configuration>/Gex.wuhb`.
- CMake target `main` (Android) → outputs `libmain.so`.

## Build Pitfalls (Do Not Break These)

1. **No retail `.bin` options:** Never reintroduce build-time `.bin` variables. The runtime table generator emits zero-initialized storage; MSVC also uses its generated MASM spans. Preserve alias offsets, alignment, and `runtime-table-layout`.
2. **Apple Mach-O data sections:** Preserve the `NOT APPLE` guard on `gex_recovered`. Adding `-fdata-sections` or `-Wl,-dead_strip` to that target can break the generated retail spans. This is not a ban on those flags for unrelated targets.
3. **Dreamcast RAM/I-cache flags:** Keep `-Os -fno-lto ...` on `gex_recovered` for `DREAMCAST` (~1 MB RAM savings and SH-4 8 KB I-cache locality).
4. **UWP test targets:** Build `gex_uwp`, `uwp-package` or `uwp-sign` in `build/uwp-x64`; unit test executables do not link UWP CoreWindow entrypoints (`src/platform/uwp/main.cpp`).
5. **Library link order:** Static circular references between `gex_recovered`, `gex_platform`, and `gex_renderer_software` are intentional on GNU/LLD linkers; preserve the target link order.
6. **Artifact staging:** Keep all build outputs, temporary test files, and packaged images inside `build/` or `bin/` — never in `/tmp`.
7. **MSVC host tools:** The AUR setup is `msvc-wine-git`, not the legacy `cl` wrapper. C++/CX stays in SDL2 WinRT and its bootstrap; the game remains ordinary C++17. Do not bypass compiler checks or reuse MinGW FFmpeg objects.
