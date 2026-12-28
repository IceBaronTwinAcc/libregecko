# Guide: Existing Platforms & Adding New Platforms

Read this when modifying platform-specific code or adding a new target platform.

## Existing Platform Matrix

| Platform | `GEX_PLATFORM_BACKEND` | Key Source Files | Output / Packaging |
| --- | --- | --- | --- |
| Linux | `SDL2` (auto) | `src/platform/sdl2/*`, `asset_picker_linux.cpp`, `launcher.cpp` | `gex` |
| Windows (MSVC; MinGW retained) | `SDL2` (auto) | `src/platform/sdl2/*`, `src/platform/win32/asset_picker.cpp`, `launcher.cpp` | `Gex.exe` |
| Windows / Xbox (UWP, MSVC) | `UWP` | Shared `sdl2/*`; thin `uwp/main.cpp`, `runtime.cpp`, native asset picker | `Gex.exe`, `Gex.winmd`, `uwp/AppxManifest.xml` |
| macOS | `SDL2` | `src/platform/sdl2/*`, `src/platform/macos/asset_picker.mm`, `launcher.cpp` | `Gex` |
| Android | `SDL2` | `GexSetupActivity.kt` (import), `GexActivity.kt`, `src/platform/android/touch_input.cpp` | `libmain.so` / APK |
| WebAssembly | `SDL2` (Emscripten) | `web/gex_boot.js` (variant selection, import, persistence), `src/platform/launcher.cpp` | `gex_web_threaded.js` + `.wasm`, `gex_web.js` + `.wasm` fallback |
| Sega Dreamcast | `DREAMCAST` (`CUSTOM` renderer) | `src/platform/dreamcast/*` | `gex_dc.elf` |
| Nintendo Wii / Wii U Wii mode | `WII` (`SOFTWARE` renderer) | Native `wii/` GX/bootstrap/timers, shared `sdl2/` input/audio | `Gex.elf`, `boot.dol` |
| Nintendo GameCube (experimental) | `GAMECUBE` (`SOFTWARE` renderer) | Shared native `wii/` presentation/bootstrap and `sdl2/` input/audio; no Wii Remote APIs | `Gex.elf`, `boot.dol` |
| Nintendo Wii U (native, experimental) | `SDL2` (`SOFTWARE` renderer) | `src/platform/wiiu/main.cpp`, shared `src/platform/sdl2/*` | `Gex.elf`, `Gex.rpx`, `Gex.wuhb` |
| Headless / CI | `NULL` | `src/platform/null/*`, `asset_picker_stub.cpp`, `launcher.cpp` | `gex` |

## Adjusting an Existing Platform

1. Keep platform-specific `#ifdef`s inside `src/platform/` (avoid sprinkling `#ifdef __ANDROID__` or `#ifdef GEX_UWP` into `src/engine/` or `src/game/` unless strictly required for UI options like `options_menu.cpp`).
2. Follow the [branding conventions](licensing-and-branding.md#3-branding--naming) and the [user-visible text rules](../../AGENTS.md#non-negotiable-rules). Do not rename existing package IDs, save paths, JNI symbols, or loader filenames just to enforce branding; they are compatibility boundaries.
3. If modifying shared `sdl2/` files, check Linux, Windows, macOS, Android, WebAssembly, and UWP. Wii/GameCube also share input/audio while retaining native presentation.
4. Cross-compile any affected targets available under `build/` (e.g., `cmake --build --preset mingw --target gex_desktop`, `cmake --build build/uwp-x64 --target gex_uwp`, `cmake --build build/wasm`).
5. For installer, app bundle, or disc image changes, follow [Packaging & Release](release-and-packaging.md). A successful cross-build does not verify installation or runtime behavior.
6. UWP keeps `LocalFolder/Gex` assets and `LocalFolder` saves/settings. Handle `SDL_APP_WILLENTERBACKGROUND` in an event watch, not only polling: SDL's WinRT dispatcher can block until resume. Do not access UI/game state from the worker-thread `SDL_APP_DIDENTERBACKGROUND` event.
7. bgfx supports desktop SDL2, UWP CoreWindow/D3D11, Android ANativeWindow/Vulkan or OpenGL ES 3, and WebGL 2. Android Gradle includes it by default. Native API preferences in the Video tab take effect on the next launch; initialization checks capabilities and falls back through available APIs, then to Software. On UWP/Android, release graphics resources before suspension and reconstruct them after foreground return; do not create an SDL window renderer alongside bgfx.
8. Android's native game state has process lifetime. When `GexActivity` finishes, complete SDL's native-thread/resource teardown before terminating the process; reopening must start a fresh native session. Background/foreground transitions must retain the process. With the debug bgfx fixture installed on a headless, silent emulator, run `python tests/android/session_relaunch.py SERIAL` to check repeated GLES launches, Vulkan/Software selection, suspend/resume and process teardown without retail assets. Never run this fixture on a visible physical display.

## Checklist: Adding a New Platform

Follow these steps in order:

1. **Decide backend reuse:**
   - If the platform has SDL2, extend the `SDL2` branch in `CMakeLists.txt` (like `ANDROID`, `EMSCRIPTEN`, `APPLE`).
   - Otherwise, add a backend in `CMakeLists.txt`: update the cache choices, validation, source selection, and target branch. Create `src/platform/<name>/`.
2. **Implement required PAL units (`include/gex/platform/`):**
   - `timer.cpp` — monotonic clock + sleep (`timer.h`).
   - `pcm_output.cpp` — audio output backend (`audio.h`, `pcm_output.h`).
   - `video.cpp` — `VideoWindow` creation, event pump, frame presentation (`video.h`).
   - `joystick.cpp` / input glue — logical actions (`input.h`).
   - `memory.cpp` — if not using default `stdio`/malloc allocator.
   - Asset I/O — reuse `src/platform/stdio/cdio.cpp` if it fits or implement the `gex_cdio_*` contract in `include/gex/platform/fs.h`. Check seek widths, case lookup, and file cleanup.
   - `save_file.cpp` — reuse `src/platform/stdio/save_file.cpp` if POSIX/stdio paths work, or implement platform save storage (like `dreamcast/save_vmu.cpp`).
   - Asset picker — implement `asset_picker.cpp` or link `src/platform/asset_picker_stub.cpp` if the platform handles asset selection in its own shell/UI.
3. **Renderer selection:**
   - Default to `GEX_RENDERER_BACKEND=SOFTWARE`.
   - Only use `CUSTOM` if implementing a dedicated `gex::RendererBackend` (hardware GPU/PVR).
4. **Entrypoint & asset loading:**
   - Reuse `src/platform/launcher.cpp` if standard `main(argc, argv)` works, or write `src/platform/<name>/main.cpp` calling `gex::load_retail_data_from_exe()` before `GameMain`.
5. **Toolchain & CMake wiring:**
   - Add toolchain file in `cmake/<name>.cmake` (if cross-compiling) and optionally a preset in `CMakePresets.json`.
   - Wire sources, link libraries, and optional static FFmpeg prefix in `CMakeLists.txt`.
   - Set `OUTPUT_NAME` to `"Gex"` (or `"gex"` on case-sensitive Unix where a sibling `Gex/` folder may exist).
6. **Documentation & licensing:**
   - Document build prerequisites and commands in `docs/building.md`.
   - Report any new SDK/library dependencies and their licenses to the user (see [licensing-and-branding.md](licensing-and-branding.md)).
