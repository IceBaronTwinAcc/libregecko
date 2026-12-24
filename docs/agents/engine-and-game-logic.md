# Guide: Engine & Game Logic Work

Read this when editing `src/engine/`, `src/game/`, `include/gex/engine/`, `include/gex/game/`, or `tools/`.

## Trace a Behavior Change

1. Start with the failing behavior or named symbol. Read its declaration,
   callers, and nearest fixture. For a retail address, look up the mapping
   in `tools/functions.tsv` and any override in `tools/symbol_renames.json`.
2. Fix the engine or game rule there. Put device, OS, and presentation
   differences behind the [PAL](pal-and-renderer.md). Keep unrelated changes
   to recovered behavior out of a portability fix.
3. Treat runtime behavior checks and original x86 byte matching as different
   kinds of evidence. LibreGecko does not require a sibling decompilation
   checkout or its verification service to build or test.

## Module Boundaries

- **`src/engine/`** — Reusable runtime systems:
  - `archive/` — Block/sector archive loader and scheduler.
  - `audio/` — Sound bank, SFX/music cues, positional audio.
  - `glob/` — GLOB animation/frame/extra runtime records.
  - `math/` — Fixed-point / trig helpers.
  - `render/` — Hardware-agnostic draw lists, VRAM cache, palettes, text, rez effects.
  - `render/software/` — Optional software rasterizer (excluded when `GEX_RENDERER_BACKEND=CUSTOM`, e.g., Dreamcast PVR).
  - `script/` — Native 86-entry script dispatcher and opcodes.
- **`src/game/`** — Game-specific logic:
  - `collision/`, `core/`, `input/`, `level/`, `objects/`, `player/`, `ui/`.
- **Dependency rule:** `src/engine/` and `src/game/` must NEVER include SDL2, Win32, WinRT, Android, Emscripten, or KOS headers. Call platform services only through `include/gex/platform/`.

## Runtime Retail Tables (Critical)

- Retail tables are NOT compiled into binaries. At CMake configure time, `tools/generate_runtime_table.py --runtime-loader` generates `build/<preset>/portable/retail_tables_runtime.cpp` from `tools/functions.tsv`, `tools/symbol_renames.json`, and repo headers/sources.
- At runtime, `gex::load_retail_data_from_exe()` (`src/game/core/retail_data.cpp`) validates the 4 startup FNV-1a checksums and calls `gex::load_retail_tables_from_exe_file()` to populate all 23 mutable tables directly from `GEX.exe`.
- **Do not** mark runtime-populated retail tables `const` (e.g., `gScriptNativeFunctionTable`, `kGameObjectDefinitions`, `gex_tile_attributes`).
- **Adding/renaming a game function referenced by retail tables:**
  1. Update its declaration/definition in `include/gex/` and `src/`.
  2. Preserve the verified retail address and check `tools/functions.tsv` and `tools/symbol_renames.json` for the native symbol mapping. Do not invent or renumber retail addresses.
  3. Rerun the same CMake configure command so `portable/retail_tables_runtime.cpp` regenerates; never edit that output.
  4. Check that migrated callbacks are reachable through the generated lookup. Do not add dependencies on archived Win32 functions or ignore failed lookups to make a build or boot pass.

## Portability & Alignment Rules

The `linux-native` and `linux-alignment` presets compile with `-fsanitize=alignment`, and the port targets 32-bit, 64-bit, ARM, x86, SH-4, and WebAssembly:

- **No unaligned pointer casts:** Read/write packed binary data (maps, GLOBs, palettes, script streams) bytewise with little-endian helpers, never via `*(uint32_t *)ptr`.
- **Retail scalar boundaries:** `RUNTIME_NATIVE_SCALARS` in the runtime table generator describes native numeric fields, including mixed name/key rows. Do not swap an entire mixed span: byte selectors, strings and serialized palette headers/colors must remain unchanged.
- **Sprite assets:** Use `read_sprite_image_header` and `read_sprite_image_segment` rather than native struct overlays. Image segments advance by eight serialized bytes; texture cache IDs are native numeric values.
- **No pointer-to-`int` / `int`-to-pointer casts:** Use native pointers or cache IDs/indices (64-bit hosts truncate pointers in 32-bit integers).
- **No signed overflow or UB shifts:** Use unsigned arithmetic for wrapping/bit-shifts.
- **Function pointers:** Use the declared callback signature when invoking a function. Keep erasure (`ErasedFn`) inside the existing generated lookup; do not call an erased pointer or store it as a `void *`. The Emscripten build flag is not a reason to add new mismatched call signatures.
- **No `-fdata-sections` assumptions on Apple:** Contiguous generated `.data` spans rely on section order; do not split retail data spans across translation units.

## What Not to Touch

- `src/platform/win32/legacy/` — Archived retail Win32 launcher/dialogs kept only for source auditing (`audit-recovered`). Not linked into `Gex`.

## Verification Checklist

1. Build & run `linux-native` and `linux-null` ctests (with `SDL_AUDIODRIVER=dummy`).
2. If you touched archives, scripts, VRAM, palettes, or GLOBs, also run `tests/native` (`native-components`).
3. If you touched startup, saves, or retail tables, run `gex_boot_test` against a local `GEX.exe` (see [debugging-and-testing.md](debugging-and-testing.md)).
