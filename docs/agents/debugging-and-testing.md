# Guide: Debugging & Testing

Read this when diagnosing bugs, crashes, sanitizer failures, or verifying changes.

## Isolate the Failure

1. Record the failing command, commit, platform/backend, renderer, and relevant
   settings. Confirm the symptom on an unchanged baseline when possible.
2. Choose the smallest reproducer: a CTest case (`asset-setup` for picker
   logic; see the command below), an odd-address component fixture for
   packed data, or the retail boot fixture for startup-to-hub behavior. See
   [Testing & Verification](../testing.md) for fixture coverage.
3. Compare software-rendered `linux-null` and `linux-native` when both can
   exercise the symptom. A failure on both points toward shared code; a
   failure on only one points toward a backend or configuration difference.
   `NULL` cannot verify window events, real audio output, or custom rendering.
4. Capture the first failing assertion or symbolized stack before changing
   code. Fix the root cause, rerun the same reproducer, and then check the
   affected backend and nearest regression tests.

## Validate on an Emulator or Device

Use the actual target artifact for rendering, timing, input, audio, or storage
changes. Record emulator/device version, renderer, and relevant settings
(for example, Flycast's dynarec state for timing comparisons). Use disposable
save/settings data and mute automated runs. Compare the same scene and input
against the baseline. If only cross-compilation is available, report that the
runtime behavior was not verified. See [Packaging & Release](release-and-packaging.md)
for clean-install checks.

## Test Suites

Run `node --test tests/web_runtime.test.cjs` to check WebAssembly variant
selection without retail data. A browser smoke test should additionally load
both staged artifacts: try filtered rendering on an isolated multicore page,
then verify the serial build loads on a single reported CPU and without
isolation headers.

### 1. Standard CTest Suites (Fast, No Retail Assets Needed)

Run from the repository root. Start with `linux-null` for shared logic;
add `linux-native` when SDL2 or desktop presentation is affected or when
checking a shared interface on both backends. See
[build prerequisites](../building.md#prerequisites) if configure fails.

```sh
cmake --preset linux-null &&
  cmake --build --preset linux-null &&
  SDL_AUDIODRIVER=dummy ctest --preset linux-null --no-tests=error

# Focused example: desktop asset-picker logic without opening a GUI.
cmake --preset linux-native &&
  cmake --build --preset linux-native --target gex_asset_setup_test &&
  SDL_AUDIODRIVER=dummy ctest --preset linux-native --no-tests=error -R '^asset-setup$'
```

For the full SDL2 suite, build `linux-native` without `--target` and run
its CTest command without `-R`. The Linux and native-component CTest presets
set SDL's video and audio drivers to `dummy`; set both explicitly when
launching a native test outside CTest. `--no-tests=error` catches a wrong
selector or a cache with `BUILD_TESTING=OFF`.

### 2. Native-Width Component Tests (ASan + UBSan)
```sh
cd tests/native
cmake --preset native-components
cmake --build --preset native-components
SDL_AUDIODRIVER=dummy ctest --preset native-components --no-tests=error
```
Tests archives, packed parallax, scripts, VRAM upload queue, palettes, object intro tracker, and music streaming with odd-address buffers.

### 3. Retail Headless Boot Test (`gex_boot_test`)
Requires a [supported local retail folder](../building.md#required-retail-game-files).
Build `gex_boot_test` with the `linux-native` preset first. From the repository
root, isolate save and settings files in a unique scratch directory under `bin/`:
```sh
(
  build_dir="$PWD/build/linux-native"
  mkdir -p bin || exit 1
  scratch=$(mktemp -d "$PWD/bin/boot-test.XXXXXX") || exit 1
  trap 'rm -f "$scratch/save.bin" "$scratch/settings.bin"; rmdir "$scratch"' EXIT
  cd /path/to/retail/Gex || exit 1
  GEX_SAVE_PATH="$scratch/save.bin" GEX_SETTINGS_PATH="$scratch/settings.bin" \
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy UBSAN_OPTIONS=halt_on_error=1 \
    "$build_dir/gex_boot_test" ./GEX.exe --silent
)
```
Drop `--silent` and leave `GEX_BOOT_SILENT` unset to also exercise playback
with the SDL dummy device. The audio-enabled check needs `MUS/` and `VFX/`.

### 4. Retail Resource & Terrain Fixture (`gex_cdio_test`)
Build `gex_cdio_test` with the `linux-native` preset. Run from the retail folder
with `SDL_AUDIODRIVER=dummy`; see [fixture coverage and flags](../testing.md#retail-resource--terrain-fixtures-gex_cdio_test).

### 5. Native FMV Presentation

An FFmpeg-enabled build provides `gex_fmv_test`. Without a renderer override it
records decoded frames; `GEX_FMV_RENDERER` additionally presents 30 frames from
each movie through a real window and verifies the requested API is active:

```sh
SDL_AUDIODRIVER=dummy GEX_FMV_RENDERER=4 \
  build/linux-bgfx/gex_fmv_test /path/to/retail/Gex/AVI/GEX000.AVI \
  /path/to/retail/Gex/AVI/GEX001.AVI /path/to/retail/Gex/AVI/GEX002.AVI
```

Use `0` for Software or `1` for OpenGL. Native GPU checks require a real display,
not SDL's dummy video driver. Missing movies must fail rather than report playback
success. Check `GEX_ENABLE_FFMPEG` and the static-library prefix if movies are skipped.

Keep automated GPU tests headless as well as silent. On Linux, an isolated
`gamescope --backend headless --expose-wayland` compositor can use the hardware
GPU with the parent `DISPLAY` and `WAYLAND_DISPLAY` unset. Inside it, use
`SDL_VIDEODRIVER=x11` for the hidden-window pixel fixture; use Wayland for normal
window, pacing, and FMV checks. A hidden Wayland window can stall while waiting
for presentation callbacks. Xvfb is not suitable for hardware performance
measurements because missing DRI3 support can force software rendering.

## Input Demo Capture

The launcher accepts `--record-demo PATH` and `--replay-demo PATH` for developer
reproduction runs. Record from a fresh process and exit through the game's Quit
action to finalize the stream. Recordings contain the initial save/settings,
logical input polls and sampling phases, level/frame/player/camera checkpoints,
RNG diagnostics, monotonic poll timestamps and the initial logical viewport width.
They contain no retail assets. Keep recordings private under `build/` or `bin/`,
not in git.

On Android, create `record-demo.request` in the app's external files directory
(`/sdcard/Android/data/com.gex.port/files/`) before manually launching the game.
The request is consumed once, skips startup movies and writes
`demo-TIMESTAMP.gxdemo` there. Pull the file after quitting; a force-stop can
leave an unfinished recording. `GEX_BOOT_RECORD_DEMO=PATH` also records the
headless retail boot fixture's scripted title-to-hub route.

Playback uses the captured save/settings in memory, including subsequent writes,
and must not overwrite normal saves/settings. It restores the captured width and
rejects input-phase or gameplay checkpoint mismatches rather than correcting
positions or silently accepting divergence. The `input-demo-roundtrip` CTest
covers roundtrip, input-side pause effects, storage isolation, divergence and
corrupt/truncated files. Use the same game assets and matching source build for
retail playback; synthetic tests alone do not prove a recorded route deterministic.
Keep automated replays headless and silent.

## Common Failure Modes & Where to Look

| Symptom | Likely Cause & Fix |
| --- | --- |
| Undefined reference to legacy Win32 symbol at link time | Read the linker's referring object. If it is `retail_tables_runtime.cpp`, inspect how the generator selected that callback. Do not exclude a callback solely to silence the linker. |
| `gex::load_retail_data_from_exe()` fails | Check the first startup error and compare the selected retail executable with the [reference fingerprint](../building.md#required-retail-game-files). The loader reads the path supplied by its caller; see `src/game/core/retail_data.cpp`. |
| `gex_boot_test` stalls on title/save screen | Verify isolated save/settings paths and inspect the title and hub frame counts. If input is implicated, trace held and just-pressed actions in `tests/boot.cpp`. |
| `runtime error: load of misaligned address` (UBSan) | Direct cast of packed asset pointer instead of bytewise little-endian read. Fix with bytewise helper. |
| `gex_save_test` fails on remote IDs | `gRemoteObjectId` is zero-initialized until `GEX.exe` loads; unit tests must seed synthetic fixtures. |
| Audio hangs or errors in CI/headless | Check the selected backend and use the [silent settings for SDL2 or Wine](../testing.md#silent--headless-execution). A run with the sound worker disabled does not validate PCM. |
| Checking for accidental retail data | A `strings` scan is only a spot check; it cannot detect arbitrary binary tables or compressed files. Audit build inputs and staged files as described in [Packaging & Release](release-and-packaging.md). |
