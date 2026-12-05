# Building & Running

The port builds and runs natively on **64-bit Linux**, **32-bit Linux** (`-fsanitize=alignment`), and **32-bit Windows** (i686 MinGW).

## Prerequisites

- **Linux (SDL2 backend):** Clang, C/C++ libraries and headers, X11, and SDL2 (plus 32-bit multilib for `linux-alignment`).
- **Windows cross-build:** i686 MinGW toolchain.
- **Retail data generation:** Python 3 is used only to generate retail data tables into the build directory from user-supplied retail metadata.

## Backend Configuration

- **`GEX_PLATFORM_BACKEND`** selects `AUTO`, `SDL2`, `WIN32`, or `NULL`:
  - `AUTO` uses `WIN32` with MinGW and `SDL2` otherwise.
  - `NULL` discards frames and PCM while advancing playback, with no SDL2, X11, or Win32 API dependencies.
  - `gex_platform` uses the selected backend in `src/platform/sdl2/`, `src/platform/win32/`, or `src/platform/null/`.
- **`GEX_RENDERER_BACKEND`** is independent of `GEX_PLATFORM_BACKEND`:
  - `SOFTWARE` (default) links the software rasterizer as the fallback when no renderer is bound.
  - `CUSTOM` omits it; the port must bind a `gex::RendererBackend` before rendering.

## CMake Presets

```sh
# 64-bit native Linux
cmake --preset linux-native
cmake --build --preset linux-native
ctest --preset linux-native

# Linux headless backend (no SDL2 or X11)
cmake --preset linux-null
cmake --build --preset linux-null
ctest --preset linux-null

# 32-bit Linux with alignment sanitizer
cmake --preset linux-alignment
cmake --build --preset linux-alignment
ctest --preset linux-alignment

# 32-bit Windows cross-build (i686 MinGW)
cmake --preset mingw
cmake --build --preset mingw
```

### Archive & Audit Targets

```sh
cmake --build build/linux --target gex_recovered
cmake --build build/linux --target audit-recovered
```

Use the same targets with `build/mingw` for Windows. The archive builds all 1,322 snapshot translation units. The optional audit distinguishes files that compile without exporting a function body from missing source and compilation errors. It also reports external symbol references and conflicts independently of archive creation. The archive still contains the unused retail Win32 launcher and dialogs for source auditing; those are not part of the portable `GameMain` path.

## Extracting Retail Data Tables

The optional object, tile, script, movement, player-state, and voice tables preserve retail data and slot order. The extractor reads data only from a locally supplied copy of the exact retail revision listed in the decompilation README; the native build never links or runs the retail executable, and extracted data is not distributed with the port. The build rebinds callbacks and data pointers to native symbols; it does not call addresses in the original executable. Keep the extracted data and generated files under `build/`.

### Startup Extracts (Runtime Arguments)

```sh
python3 tools/extract_level_data.py /path/to/retail/GEX.exe build/linux/levels.bin
python3 tools/extract_level_data.py --demo-sequence /path/to/retail/GEX.exe build/linux/demo-levels.bin
python3 tools/extract_level_data.py --strings /path/to/retail/GEX.exe build/linux/strings.bin
python3 tools/extract_level_data.py --sound-sizes /path/to/retail/GEX.exe build/linux/sound-sizes.bin
```

### Build-Time Tables (CMake Options)

```sh
python3 tools/extract_level_data.py --object-definitions /path/to/retail/GEX.exe build/linux/objects.bin
python3 tools/extract_level_data.py --tile-attributes /path/to/retail/GEX.exe build/linux/tile-attributes.bin
python3 tools/extract_level_data.py --script-tables /path/to/retail/GEX.exe build/linux/script-tables.bin
python3 tools/extract_level_data.py --script-routines /path/to/retail/GEX.exe build/linux/script-routines.bin
python3 tools/extract_level_data.py --corner-motion /path/to/retail/GEX.exe build/linux/corner-motion.bin
python3 tools/extract_level_data.py --player-motion /path/to/retail/GEX.exe build/linux/player-motion.bin
python3 tools/extract_level_data.py --object-runtime /path/to/retail/GEX.exe build/linux/object-runtime.bin
python3 tools/extract_level_data.py --collision-effects /path/to/retail/GEX.exe build/linux/collision-effects.bin
python3 tools/extract_level_data.py --object-effects /path/to/retail/GEX.exe build/linux/object-effects.bin
python3 tools/extract_level_data.py --object-palettes /path/to/retail/GEX.exe build/linux/object-palettes.bin
python3 tools/extract_level_data.py --voice-situations /path/to/retail/GEX.exe build/linux/voice-situations.bin
python3 tools/extract_level_data.py --level-selector /path/to/retail/GEX.exe build/linux/level-selector.bin
python3 tools/extract_level_data.py --menu-graphics /path/to/retail/GEX.exe build/linux/menu-graphics.bin
python3 tools/extract_level_data.py --title-data /path/to/retail/GEX.exe build/linux/title-data.bin
python3 tools/extract_level_data.py --player-effects /path/to/retail/GEX.exe build/linux/player-effects.bin
python3 tools/extract_level_data.py --hub-tv /path/to/retail/GEX.exe build/linux/hub-tv.bin
python3 tools/extract_level_data.py --results-ui /path/to/retail/GEX.exe build/linux/results-ui.bin
python3 tools/extract_level_data.py --encounter-motion /path/to/retail/GEX.exe build/linux/encounter-motion.bin
python3 tools/extract_level_data.py --player-states /path/to/retail/GEX.exe build/linux/player-states.bin
python3 tools/extract_level_data.py --state-names /path/to/retail/GEX.exe build/linux/state-names.bin

cmake -S . -B build/linux \
    -DGEX_OBJECT_DEFINITIONS="$PWD/build/linux/objects.bin" \
    -DGEX_TILE_ATTRIBUTES="$PWD/build/linux/tile-attributes.bin" \
    -DGEX_SCRIPT_TABLES="$PWD/build/linux/script-tables.bin" \
    -DGEX_SCRIPT_ROUTINES="$PWD/build/linux/script-routines.bin" \
    -DGEX_CORNER_MOTION="$PWD/build/linux/corner-motion.bin" \
    -DGEX_PLAYER_MOTION="$PWD/build/linux/player-motion.bin" \
    -DGEX_OBJECT_RUNTIME="$PWD/build/linux/object-runtime.bin" \
    -DGEX_COLLISION_EFFECTS="$PWD/build/linux/collision-effects.bin" \
    -DGEX_OBJECT_EFFECTS="$PWD/build/linux/object-effects.bin" \
    -DGEX_OBJECT_PALETTES="$PWD/build/linux/object-palettes.bin" \
    -DGEX_VOICE_SITUATIONS="$PWD/build/linux/voice-situations.bin" \
    -DGEX_LEVEL_SELECTOR="$PWD/build/linux/level-selector.bin" \
    -DGEX_MENU_GRAPHICS="$PWD/build/linux/menu-graphics.bin" \
    -DGEX_TITLE_DATA="$PWD/build/linux/title-data.bin" \
    -DGEX_PLAYER_EFFECTS="$PWD/build/linux/player-effects.bin" \
    -DGEX_HUB_TV="$PWD/build/linux/hub-tv.bin" \
    -DGEX_RESULTS_UI="$PWD/build/linux/results-ui.bin" \
    -DGEX_ENCOUNTER_MOTION="$PWD/build/linux/encounter-motion.bin" \
    -DGEX_PLAYER_STATES="$PWD/build/linux/player-states.bin" \
    -DGEX_STATE_NAMES="$PWD/build/linux/state-names.bin"
cmake --build build/linux
```

## Running `gex_desktop`

With all retail tables enabled, the standalone launcher (`gex_desktop` or `gex_desktop.exe`) runs the original game entry point and sound worker using the native desktop window, action input, and PCM audio backends. Run it from the retail asset directory (the directory containing `IDL/GEX000.IDL` and `LEV`) with paths to the four startup extracts:

```sh
/path/to/build/linux/gex_desktop \
    /path/to/retail-strings.bin /path/to/retail-level-directory.bin \
    /path/to/retail-demo-sequence.bin /path/to/retail-sound-sizes.bin
```

Intro movies are skipped.

### Default Desktop Controls

| Action | Key |
| ------ | --- |
| Move | Arrow keys |
| Jump | `X` |
| Whip | `Z` |
| Lash | `C` |
| Run | `V` |
