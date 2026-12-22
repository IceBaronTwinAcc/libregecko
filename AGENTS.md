# LibreGecko — AI Agent Instructions

**Start here.** Pick the closest task guide below, then follow its links if the change crosses a boundary. These instructions apply to LibreGecko, not to a separate matching-decompilation checkout.

## Non-Negotiable Rules

1. **Zero retail data in git or compiled binaries.** Never commit retail `GEX.exe` bytes, extracted `.bin` tables, retail strings, sprites, audio, or levels. All retail tables are loaded at runtime from the user's `GEX.exe` via `gex::load_retail_data_from_exe()`.
2. **Naming split:**
   - Source code, CMake project names, GitHub/developer docs, and technical metadata use **`LibreGecko`**.
   - User-visible artifacts (window titles, dialogs, app display names, executable names `gex` / `Gex.exe`) use **`Gex`**.
3. **Licensing (`GPL-2.0-or-later`):** Never copy code, shaders, or libraries with incompatible or unclear licenses (e.g., GPLv2-only mixed with GPLv3/Apache-2.0, proprietary/NC licenses, or unlicensed snippets). Report any new third-party license/attribution details to the user (see Rule 6 before touching `README.md`).
4. **Code style:** C++17, `.clang-format` (4-space indent, 120-column limit, LLVM brace style, `SortIncludes: Never`). Keep changes surgical; do not modify `src/platform/win32/legacy/`.
5. **Silent & clean testing:** Always run SDL/native tests with `SDL_AUDIODRIVER=dummy`. Never leave temporary files in `/tmp`; stage build/test artifacts under `build/` or `bin/`.
6. **No AI-written text in `README.md`:** Edit `README.md` only when the user explicitly requests it. Use the user's exact wording for additions and replacements, limit edits to the requested sections, and do not rewrite or polish existing prose. If wording is missing, ask for it before editing.
7. **No AI-written in-game or other user-visible text:** All text shown to users in final builds (including menus, dialogs, error messages, prompts, labels, tooltips, and platform strings) must use the user's exact wording. If the wording is missing, ask for it. If the user is unavailable, use a clear development-only `TODO_USER_TEXT: <context>` placeholder, request the final wording when reporting the work, and never ship the placeholder.

## Working Loop

1. Identify the owning layer and read its implementation, callers, and closest test before editing.
2. Change the source of truth, not generated output. Preserve unrelated work and do not invent missing assets, SDKs, or test results.
3. Run the smallest check that can catch the regression, then cover affected backends. Report any target you could only compile, or could not verify.

## Repository Map

- `include/gex/` — Public headers: `types.h`, `engine/`, `game/`, `platform/` (PAL).
- `src/engine/` — Architecture-independent engine (`archive/`, `audio/`, `glob/`, `math/`, `render/`, `render/software/`, `script/`).
- `src/game/` — Decompiled game logic (`collision/`, `core/`, `input/`, `level/`, `objects/`, `player/`, `ui/`).
- `src/platform/` — Platform Abstraction Layer implementations (`sdl2/`, `win32/`, `uwp/`, `macos/`, `android/`, `dreamcast/`, `null/`, `stdio/`) plus shared helpers (`launcher.cpp`, `asset_setup.cpp`, `pixel_scaler.cpp`, `ffmpeg_video.cpp`).
- `tools/` — Runtime table loader generator (`generate_runtime_table.py`, `functions.tsv`, `symbol_renames.json`, `audit.py`).
- `tests/` — Unit tests, `tests/native/` (ASan/UBSan component tests), and `tests/boot.cpp` (headless retail boot).
- `cmake/`, `android/`, `uwp/`, `web/` — Platform toolchains and packaging manifests.

## Task Routing Table

Read the matching guide before starting work:

| Task Type | Topics Covered | Read This Guide |
| --- | --- | --- |
| Engine or game logic | `src/engine/`, `src/game/`, runtime retail tables (`generate_runtime_table.py`, `functions.tsv`, `retail_data.cpp`), alignment/endianness, scripts, `win32/legacy/` | [docs/agents/engine-and-game-logic.md](docs/agents/engine-and-game-logic.md) |
| PAL & Renderer | `include/gex/platform/`, `VideoWindow`, `RendererBackend` (`SOFTWARE` vs `CUSTOM`), pixel scalers & `bilateral-2p` debanding, asset setup/pickers, audio, input, FMV, saves | [docs/agents/pal-and-renderer.md](docs/agents/pal-and-renderer.md) |
| Existing or new platforms | Platform matrix (Linux, Win32, UWP, macOS, Android, WebAssembly, Dreamcast, NULL), platform `#ifdef`s, step-by-step new-platform checklist | [docs/agents/platforms.md](docs/agents/platforms.md) |
| Build & CMake config | `CMakeLists.txt`, `CMakePresets.json`, backend/FFmpeg options, target vs output names, Apple Mach-O `-fdata-sections`, Dreamcast `-Os`, UWP link rules | [docs/agents/build-and-config.md](docs/agents/build-and-config.md) |
| Debugging & testing | `ctest` presets, `tests/native/`, `gex_boot_test`, `gex_cdio_test --retail`, `SDL_AUDIODRIVER=dummy`, `GEX_SAVE_PATH`, UBSan/ASan, symptom-to-fix table | [docs/agents/debugging-and-testing.md](docs/agents/debugging-and-testing.md) |
| Packaging & release | Artifact staging, signing, clean-install smoke tests, retail-data checks, license notices and corresponding source | [docs/agents/release-and-packaging.md](docs/agents/release-and-packaging.md) |
| Licensing & branding | Retail data and redistribution, GPLv2+/GPLv3+ compatibility matrix, `LibreGecko` vs `Gex` naming | [docs/agents/licensing-and-branding.md](docs/agents/licensing-and-branding.md) |

For first-time configuration, see [Building](docs/building.md#building).
For runnable verification commands, see [Test Suites](docs/agents/debugging-and-testing.md#test-suites).
