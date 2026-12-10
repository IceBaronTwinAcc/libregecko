# LibreGecko — Testing & Verification

## Native-Width Component Tests

Native-width component checks can be built separately without SDL or host audio:

```sh
cd tests/native
cmake --preset native-components
cmake --build --preset native-components
ctest --preset native-components
```

These checks use test connectors and are not a native-width game build. They cover:

- Native archive ownership, block initializer, scheduler, completion, link resolver, and release routines with odd-address buffers and the original N+1 recycle ring.
- Packed parallax traversal, overflow behavior, script cursor preservation, and return lifetimes.
- Intrusive list sentinels, terrain/object texture traversal, packed extra-image cache setup, and the actual texture rectangle allocator (discarding uploads through test connectors and verifying unchanged packed links and released sector ownership).
- Deferred VRAM upload queue and uploader (deferred source edits, FIFO order, odd-address pixels, empty/edge rectangles, invalid bounds).
- Palette adjustment (odd-address 16/256-color conversion and extreme adjustment inputs).
- Object-introduction tracker (odd-address entries, signed coordinates, empty groups, invalid counts/indices, reference-verified horizontal/vertical scan behavior).
- Positional sound request capture without producing audio.
- In-memory music startup, wraparound, underrun, and EOF routines (also run on both desktop builds without opening an audio device).
- Primary sprite submitter (multi-image cache links and list termination).
- Desktop asset fixtures seeking beyond 2 GiB and back without creating large files.

## Retail Resource & Terrain Fixtures (`gex_cdio_test`)

Run `gex_cdio_test --retail` from your original retail asset directory (the directory containing `IDL/GEX000.IDL` and `LEV`):

- Opens the IDL, loads the font atlas from `LEV/GEX001.LEV`, and resolves/releases the global object archive `LEV/GEX002.LEV`.
- Opens the Graveyard archive read-only, checks its packed map link, and runs the recovered map-only loader and block scheduler on its 38 map blocks.
- Runs the recovered level-section opener and terrain/object texture loaders against software VRAM, then runs the recovered map resolver and checks its tile and object tables (using the primary level record without touching the transition level record).
- Exercises recovered texture/palette cache initialization, camera scroll apply/restore, terrain packet generation, priority-list linking, palette upload submission, and software rasterizer dispatch.
- Verifies both draw buffers against the reference 320×240 offscreen terrain output at Graveyard camera `(0, 704)` (35 packets, 15,634 nonzero pixels).
- Uses the Graveyard map's HUD animation group to run the recovered HUD init and draw callbacks on a fixture object and checks that HUD pixels reach the framebuffer.
- Exercises literal and formatted text through the original font packet routine using native variadic formatting.

Additional `gex_cdio_test` modes:

- `--retail-window` — Presents the terrain sample in a native window.
- `--retail /path/to/levels.bin /path/to/demo-levels.bin` — Exercises the original level directory selector and reads all three retail demo recordings through the recovered async read and completion routines (does not play back recordings or run the demo loop).
- `--retail-strings /path/to/strings.bin` — Checks original menu and demo prompt string catalog initialization.
- `--retail-sfx /path/to/sound-sizes.bin` — Exercises the recovered sound bank loader, checks all 281 sample offsets, and releases the bank (no sound device needed).

Only the fixture modes that take `.bin` paths need extracts. Generate them
locally with `tools/extract_level_data.py` and the
[reference retail executable](building.md#required-retail-game-files). From
the repository root, using a new output directory or unused output filenames:

```sh
mkdir -p build/retail-fixtures
python3 tools/extract_level_data.py /path/to/GEX.exe build/retail-fixtures/levels.bin
python3 tools/extract_level_data.py --demo-sequence /path/to/GEX.exe build/retail-fixtures/demo-levels.bin
python3 tools/extract_level_data.py --strings /path/to/GEX.exe build/retail-fixtures/strings.bin
python3 tools/extract_level_data.py --sound-sizes /path/to/GEX.exe build/retail-fixtures/sound-sizes.bin
```

Run the fixtures from the retail asset directory and pass absolute paths to
the extracts. Never commit or package them.

These modes do not run the level loop or full retail object dispatcher. The legacy
`--retail-title` and `--retail-selector` modes may still appear in the fixture's
usage message, but are not built by current project configurations. Use the
[boot fixture](#headless-retail-boot-fixture-gex_boot_test) for title-to-hub
coverage and test the level selector manually in `Gex`.

## Sprite, Rectangle, and Object Fixtures

- Separate fixtures check the sprite and solid rectangle kernels, including 768 reference cases from the original x86 routines (no original executable needed).
- The object fixture runs the recovered intro tracker through immediate and camera-triggered introduction using test callbacks (not game objects), and checks retail bonus-level progress slots, camera scroll bounds, and the original CRT random sequence shared by object callbacks.

## Input Fixture (`gex_input_test`)

- Default mode checks recovered controller initialization, polling, and held/just-pressed game actions with both retail desktop bindings and a backend emitting actions without keyboard events.
- `--window` exercises the native event path: hold Left and X together, release both, then close the window.
- `--posted-close` exercises the game-initiated close path without keyboard input.
- Desktop SDL2 builds also run `sdl-gamepad` with a virtual controller to check hot-plug, stick deadzone, held actions, menu edges, pause, and focus handling.
- This fixture does not load a level or control a player. See [controller support by build](building.md#default-desktop-controls) before testing a physical controller.

## Sound Fixture (`gex_sound_test`)

With a native window and audio device, `gex_sound_test /path/to/sound-sizes.bin` exercises recovered preview and gameplay SFX, voice loading, music loop selection and refill, and a PCM write wrapping across the end of a buffer. It also checks that the worker can pause and resume music and shut down while paused. Run from the retail asset directory using the silent audio settings below.

## Headless Retail Boot Fixture (`gex_boot_test`)

`gex_boot_test GEX.exe [--silent|--save-menu]` loads retail metadata and tables from
`GEX.exe` (just like `Gex`) and uses a headless frame sink to reach the hub
through the title and save menus. Run it from the retail asset directory
with [isolated save and settings files](agents/debugging-and-testing.md#3-retail-headless-boot-test-gex_boot_test).
It requires:

- Twelve presented hub frames with an active retail player
- Nonblack hub pixels
- Observed voice and music playback unless `--silent` or `GEX_BOOT_SILENT=1` disables the sound worker
- No open asset handles after shutdown

The boot fixture covers audio in a running level, but does not establish full-game parity (and the retail terrain check covers the sampled terrain view, not general renderer parity or a full game frame with objects and UI).

Use `--save-menu` instead of `--silent` to check the original PC password
vectors and exercise export, copy, erase, invalid input, and password import.
This silent mode requires `GEX_SAVE_PATH` to name a nonexistent file so it
can seed a slot without touching an existing save. Set `GEX_BOOT_CAPTURE_DIR`
to an existing scratch directory to capture the menu pages as PPM files
without a display. Set `GEX_ASPECT=4:3` or `GEX_ASPECT=16:9` to select the viewport.

### Silent / Headless Execution

- **`NULL` backend:** Needs no audio configuration.
- **SDL2:** The Linux CTest presets use dummy video and audio. For direct
  headless launches, set `SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy`.
- **MinGW under Wine, no audio coverage needed:** Use `Xvfb` if a window is required and disable Wine's host audio drivers for the test process:
  `WINEDLLOVERRIDES="winepulse.drv=d;winealsa.drv=d" PULSE_SERVER=/dev/null PIPEWIRE_REMOTE=nonexistent`.
- **MinGW under Wine, testing DirectSound playback:** Use `Xvfb` and a disposable `WINEPREFIX`. Do not disable Wine's ALSA driver for this run:
  1. Set `ALSA_CONFIG_PATH` to the absolute path of `tests/alsa-null.conf`.
  2. Set `PULSE_SERVER="unix:$WINEPREFIX/no-pulse"`.
  3. Run `wine reg add 'HKCU\Software\Wine\Drivers' /v Audio /t REG_SZ /d alsa /f` in that prefix before launching the tests.
  These settings route DirectSound to a null PCM device without changing host audio settings.
- **Disable sound worker:** Append `--silent` to `gex_boot_test` or set `GEX_BOOT_SILENT=1`.
