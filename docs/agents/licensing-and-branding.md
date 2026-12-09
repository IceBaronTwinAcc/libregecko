# Guide: Licensing, Copyright & Branding

Read this before adding third-party code/libraries/shaders, touching retail data handling, or changing names/UI strings.

## 1. Retail Data and Redistribution

- **Zero retail bytes:** Do not commit, embed, or distribute retail executables, extracted tables, or game assets (including converted media). See [retail file layout](../building.md#required-retail-game-files) and [release gates](release-and-packaging.md#release-gates).
- **Runtime-only loading:** The normal launcher reads metadata and tables at runtime from the user's legally obtained `GEX.exe` via `gex::load_retail_data_from_exe()`. Private fixture extracts are allowed for the [tests that explicitly need them](../testing.md#retail-resource--terrain-fixtures-gex_cdio_test); do not make them build inputs or release files.
- **Generated files:** `tools/generate_runtime_table.py --runtime-loader` may only read repo metadata (`tools/functions.tsv`, `tools/symbol_renames.json`, headers/sources) and emit zero-initialized storage + native pointer tables.

## 2. Project License & Compatibility Matrix

LibreGecko's source is **`GPL-2.0-or-later`** (see `COPYING`). Assess each
distributed combination separately. For example, the Android build uses
the GPLv3 route because it combines GPLv3 and Apache-2.0 components. Keep
each dependency's own license and notices; never add an “or later” grant
to dependency code unless upstream grants it.

| Third-Party License | Allowed in Core (`src/engine/`, `src/game/`, desktop)? | Allowed in Platform-Specific Builds (e.g., Android)? | Notes |
| --- | --- | --- | --- |
| MIT / BSD-2 / BSD-3 / zlib / ISC / Public Domain / CC0 | Yes | Yes | Preferred for new helpers and shaders. |
| LGPLv2.1-or-later / GPLv2-or-later | Usually | Usually | Verify the exact terms and any source or relinking obligations. |
| Apache-2.0 / GPL-3.0-only / GPL-3.0-or-later | Avoid for code shared with GPLv2 builds | Review for a GPLv3-compatible build | Do not assume the combination can be distributed under GPLv2 or under a future GPL version. |
| **GPL-2.0-only** | Do not add | Do not add | Project policy keeps core and platform additions compatible with GPLv3 builds. |
| Proprietary / Non-Commercial / Unlicensed / Unknown | **NO** | **NO** | Never copy or vendor. |

### Checklist When Adding Third-Party Code or Shaders
1. Record the upstream URL, exact revision, applicable license texts, and any file-level exceptions.
2. Check license compatibility for each affected build; the table is a triage aid, not approval. Escalate unclear terms before copying or linking.
3. Preserve upstream copyright and license header comments in the source file.
4. Provide the attribution details (name, URL, purpose, exact license) in your final response. **Do not modify `README.md` unless the user explicitly requested it**; when requested, update only the relevant table/section without rephrasing existing text.

## 3. Branding, Naming & User-Visible Text Rules

| Context | Use | Examples |
| --- | --- | --- |
| Source code, CMake `project()`, Gradle `rootProject.name`, UWP `<Identity>` / `<PublisherDisplayName>`, `README.md`, `docs/` | **`LibreGecko`** | `project(LibreGecko ...)`, `# LibreGecko` |
| User-visible executables, window titles, dialogs, app display names, web `<title>`, Android `app_name`, Dreamcast VMU label | **`Gex`** (`gex` on Linux) | `Gex.exe`, `gex`, `SDL_CreateWindow("Gex", ...)` |

*Why lowercase `gex` on Linux?* A user may place a retail `Gex/` asset directory next to the executable; on case-sensitive Linux filesystems, `gex` avoids colliding with `Gex/`.

### User-Visible Text Policy
- **All user-visible text in final builds** (dialogs, prompts, error messages, menu labels, tooltips, platform strings) must be supplied by the user.
- If the user is unavailable, insert a clear placeholder (e.g., `TODO_USER_TEXT: <short description>`) and explicitly request the final wording from the user when reporting completion.

### `README.md` Policy
- **Never edit `README.md` unless explicitly asked by the user.**
- When explicitly asked, change only the relevant section(s); do not rephrase, rewrite, or polish unrelated existing prose.
