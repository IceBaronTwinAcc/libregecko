# GEX Source Port

A self-contained C++17 source port of GEX (Windows 95), organized into clean domain modules with native typed structs, zero MSVC ABI shims, and no external decomp-checkout dependency.

## Directory Layout

- `include/gex/` — Shared types (`types.h`), engine headers (`engine/`), game headers (`game/`), and platform headers (`platform/`).
- `src/engine/` — Architecture-independent runtime (`archive/`, `audio/`, `glob/`, `math/`, `render/`, `render/software/`, `script/`).
- `src/game/` — Decompiled game logic organized by domain (`collision/`, `core/`, `input/`, `level/`, `objects/`, `player/`, `ui/`).
- `src/platform/` — Host connectors for Linux/SDL2 (`sdl2/`), Windows/Win32 (`win32/`), Dreamcast (`dreamcast/`), headless operation (`null/`), and archived legacy Win32 UI/DirectDraw routines (`win32/legacy/`).
- `tools/` — Offline retail table extractors (`generate_runtime_table.py`, `functions.tsv`, `audit.py`) so no copyrighted retail tables are committed.
- `tests/` — Unit, native-component (ASan+UBSan), and headless retail boot fixtures.
- `docs/` — Project documentation.

## Quick Start

```sh
cmake --preset linux-native
cmake --build --preset linux-native
ctest --preset linux-native
```

## Documentation

- [Building & Running](docs/building.md) — Prerequisites, backend options, CMake presets, retail data extraction, and launching `gex_desktop`.
- [Architecture & Portability](docs/architecture.md) — Platform/engine boundaries, native-width & alignment portability notes, remaining legacy areas, and snapshot substitutions.
- [Testing & Verification](docs/testing.md) — Native component checks, retail resource/terrain/input/sound/boot fixtures, and silent/headless test setup.
# gekkon
