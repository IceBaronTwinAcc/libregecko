# Building & Running LibreGecko

No retail game files or extracted data tables are required to build LibreGecko. Compiled binaries contain zero retail game data; all retail tables, strings, and level metadata are loaded directly from the user's own copy of `GEX.exe` at runtime.

## Prerequisites

- **Common:** Python 3 generates the runtime symbol lookup table. The command-line presets below need CMake 3.25+ and Ninja.
- **Linux:** The `linux-native` and `linux-null` presets expect `/usr/bin/clang++`. The SDL2 backend requires SDL2 and X11 development files, plus optionally `zenity`, `kdialog`, or `yad` for first launch. The `linux-alignment` preset also requires a 32-bit multilib toolchain and 32-bit SDL2/X11 libraries.
- **Linux native GPU builds:** Also require the Wayland EGL development library; native Wayland OpenGL uses the system EGL and Wayland EGL libraries rather than GLX.
- **Windows:** MSVC x64, the Windows 10 SDK, and an SDL2 source checkout (see below).
  On Arch Linux, install the AUR package `msvc-wine-git`; on Windows, use an
  x64 Visual Studio Developer Command Prompt. MinGW presets remain available.
- **Windows / Xbox (UWP):** The same MSVC/SDK installation, including C++/CX
  and WinRT metadata. Wine-hosted C++/CX also requires Microsoft's .NET
  Framework 4.8 in the compiler's isolated prefix.
- **macOS:** Xcode Command Line Tools and an SDL2 source checkout (see below).
- **Android:** JDK 17, Android SDK (API 36), NDK `27.2.12479018`, CMake 3.31.6, and an SDL2 source checkout. Use the Gradle wrapper in `android/`.
- **WebAssembly:** Emscripten SDK (`emcmake cmake`).
- **Dreamcast:** KallistiOS (KOS) toolchain (`/opt/toolchains/dc/kos`).
- **Wii:** devkitPro's `wii-dev` group, including devkitPPC, libogc, and
  libfat-ogc. The toolchain defaults to `/opt/devkitpro`; override `DEVKITPRO`
  in the environment or CMake cache when installed elsewhere.
- **GameCube:** devkitPPC, libogc, libfat-ogc, and `gamecube-cmake`.
- **Native Wii U:** devkitPPC, `wut`, `wiiu-sdl2`, `wiiu-cmake`, and `wut-tools`.
  Export `DEVKITPRO` when configuring and building (normally `/opt/devkitpro`).

## Backend Configuration

- **`GEX_PLATFORM_BACKEND`** selects `AUTO`, `SDL2`, `UWP`, `DREAMCAST`, `WII`, `GAMECUBE`, or `NULL`:
  - `AUTO` selects `DREAMCAST`, `WII`, `GAMECUBE`, or `UWP` with the corresponding toolchain and `SDL2` otherwise, including native Wii U and desktop Windows.
  - `NULL` discards video frames and PCM output while advancing playback, with no SDL2, X11, or Win32 dependencies.
- **`GEX_RENDERER_BACKEND`** is independent of `GEX_PLATFORM_BACKEND`:
  - `SOFTWARE` links the built-in software rasterizer and is the default when bgfx is not included.
  - `BGFX` is the default when `GEX_ENABLE_BGFX=ON`; SDL2 still owns windows, input, and audio.
  - `CUSTOM` omits the software rasterizer; the platform must bind a `gex::RendererBackend` (Dreamcast uses PVR).
- **`GEX_ENABLE_FFMPEG`** controls optional static FFmpeg on Linux, Win32, UWP, and macOS; CMake also requires the target's five FFmpeg archives. Android and WebAssembly detect those archives regardless of this option. Wii requires its minimal static FFmpeg build. Dreamcast uses libmpeg2; `NULL` has no movie backend.

## Building

### Experimental Atari Jaguar Demo (Not Playable Yet)

Development of this experimental port is paused. Its sources and verification
tooling are retained for possible future work.

The initial Jaguar setup uses RetroHQ's modern GNU toolchain, not the historical
`m68k-aout` compiler in `cubanismo/jaguar-sdk`. It builds `m68k-jaguar-elf`
(68000) and `jrisc-elf` (GPU/DSP, including separate DSP runtime multilibs)
C and C++ compilers. The linked soundless demo runs the original first Graveyard
level, with live gameplay and controller input, from a private development
cartridge. It remains far below playable speed: approximately 1.56-2.05 game ticks
per second on the verified stock-clock BigPEmu routes, not the intended 30 Hz. It is not a finished
port, a normal bootable cartridge, or a hardware-tested release.

On Linux, provide a host C/C++ compiler, GNU Make, Git, Bison, Flex, Texinfo,
and GMP/MPFR/MPC development libraries. CMake, Ninja, and Python 3 are needed
for the standalone smoke fixture:

```sh
JOBS=4 sh tools/build_jaguar_sdk.sh
export TMPDIR="${GEX_JAGUAR_SDK:-$PWD/bin/Jaguar/SDK}/tmp"
cmake -S tests/jaguar_sdk -B bin/Jaguar/sdk-smoke -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/jaguar.cmake" -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build bin/Jaguar/sdk-smoke
ctest --test-dir bin/Jaguar/sdk-smoke --output-on-failure --no-tests=error
```

Sources, build directories, compiler temporary files, logs, and installed tools
stay under `bin/Jaguar/SDK`. Set `GEX_JAGUAR_SDK` in the environment for both
the builder and CMake to use another SDK location; CMake also accepts
`-DGEX_JAGUAR_SDK=/absolute/path`. Builds are incremental; keep the same host
compiler and flags when reusing an SDK build directory. The builder selects
a pre-C++20 host default for compatibility with the pinned GCC's libcody;
this does not restrict the target C++ language version.

The source revisions are pinned from the upstream `jrisc` branches:

| Component | Source | Revision |
| --- | --- | --- |
| Binutils | [RetroHQ/jrisc-binutils-gdb](https://github.com/RetroHQ/jrisc-binutils-gdb/tree/jrisc) | `279e4129cb1ca843009504f225dbb87f0339f333` |
| GCC | [RetroHQ/jrisc-gcc](https://github.com/RetroHQ/jrisc-gcc/tree/jrisc) | `385bf10be63e2c8081321386ac20cb5c77cebefe` |

These GNU tools use GPL licensing, including GPL-3.0-or-later components.
The installed Jaguar startup/support code and libgcc carry the GCC Runtime
Library Exception where specified by their source headers; linker script
templates carry their own permissive notices. Keep the upstream license
texts with any redistributed tools or runtime components. The setup downloads
sources into the ignored SDK directory rather than vendoring them into git.

The base builder installs compiler front ends, libgcc, and minimal Jaguar
startup/memory/core helpers. The fixture verifies freestanding C++17 language
support, C interoperability, both GPU/DSP kernels, and cartridge code versus
writable RAM placement. The layout test does not execute guest code; the
separate emulator runner below verifies actual CPU/GPU/DSP execution.

The fixture emits `sdk-smoke.elf`, a linker map, and `sdk-smoke.bin`.
The `.bin` is a **headerless payload** linked at cartridge address `0x802000`,
with initialized data copied to `0x4000` in RAM. It is not a bootable cartridge
ROM or a game release. The CTest check inspects the actual ELF and raw payload,
including GPU/DSP local-RAM destinations and embedded initialization images;
it never tries to execute the cross-compiled binary on the host.

For the game cross-build, first install the size-optimized embedded
runtime. This downloads checksum-verified newlib 4.6.0.20260123 from
[Sourceware](https://sourceware.org/pub/newlib/) and builds matching libstdc++
from the pinned GCC source, without threads, exceptions, timezone data, or
floating-point printf support:

```sh
JOBS=4 sh tools/build_jaguar_runtime.sh
cmake -S . -B bin/Jaguar/Debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$PWD/cmake/jaguar.cmake" -DCMAKE_BUILD_TYPE=MinSizeRel
cmake --build bin/Jaguar/Debug --target gex_jaguar
```

`Gex.elf` and `Gex.bin` contain no retail assets. The separate private cartridge
contains the user's executable metadata and game files. The PAL maps immutable
archive data from ROM; writable resources retain a 68-block archive pool.
Texture pages use ROM views or bounded copy-on-write RAM storage. The V4 atlas
also indexes raw pages independently of palette and tint, reusing existing
cartridge bytes or adding raw-only pages without four converted bitmap views.
The DSP resolves uploads against this index using a fingerprint followed by
complete word comparison; a fingerprint alone never authorizes a ROM mapping.
Partial uploads can return completed pages to ROM after either CPU or DSP
conversion, while replaced native pages remain alive until their displayed
frame finishes. Lookup services VBlank restoration between bounded rows,
index steps, and collision candidates. The Object
Processor scans out native indexed and RGB16 assets, and the GPU rasterizes exact
fallback regions using GPU-local command snapshots. The DSP prunes covered native
objects and finalizes display lists, servicing VBlank header restoration between
bounded preparation steps. It also converts writable texture uploads and ROM
copy-on-write pages, checking for VBlank restoration before each bounded row of
at most eight words. This does not establish an SFX voice budget.
Paired vertical branches skip inactive groups of eight bitmaps without
reordering draws. Screen-edge tiles can retain aligned ROM views by padding
only texels that the viewport clips. Packed 4-bit GPU sprites support horizontal
and vertical mirroring without the general rasterizer; packed writes stay within
the selected 16-pixel coverage blocks. The fixed-size native atlas cache uses
alternate buckets and retains decoded bitmap metadata without additional RAM.
Shaded GPU palettes can be reused within one dispatch, while texture pages are
immutable. A bounded 8 KiB command cache reuses unchanged cartridge-backed native
objects, including translations, and invalidates overlapping texture or palette uploads.
The 512-command GPU queue uses 56-byte commands with original 16-bit triangle
vertices, saving 12 KiB without reducing capacity. The Blitter clears the back
framebuffer in phrase mode at normal bus priority. Previous-frame fallback
coverage schedules an early GPU pass while the CPU prepares native objects;
newly needed blocks use a second, disjoint pass. Both passes replay the complete
current scene in order. Native pruning uses current coverage, not the scheduling
hint, and all work finishes before the next game tick. Coverage buffers have
explicit GPU-compatible longword alignment. The reported `gpu_wait` is the
remaining wait after CPU preparation, not total GPU busy time.
The core and PAL use `-O3`; the private filesystem starts at cartridge offset
`0xb0000`, leaving the existing program-overlap guard and 6 MiB cartridge limit intact.
Each RISC kernel has a bounded local stack
and a guarded 1 KiB main-RAM stack. The 68000 has a separate 16 KiB stack;
allocation above `0x1fc000` fails.

A 90-tick headless route has verified actual Right/A-button input, jumping,
landing, camera movement, and allocation below the 2 MiB limit. This is not a
whole-level memory proof. Its heap peak is `0x1c04f4`, leaving 244,492 bytes below
the allocation ceiling, not a measurement of live allocations. The normal route
averages approximately 2.05 game ticks per second in stock-clock BigPEmu 1.221;
it is not playable. CPU scene preparation and GPU fallback rasterization remain
major performance blockers. Independent validation of all 90 input-route frames
compares every pixel to a separately rasterized full scene; native views do not
relax pixel comparisons.

A fixed 2 KiB exact-pointer-to-GLOB cache avoids repeated linear lookups. Registering
or releasing an archive's GLOBs invalidates it, preserving ownership and lookup
precedence when different archives share packed bytes. The measured lookup time
on the short profiling route fell from 18.5 to 3.3 milliseconds per tick.
Atlas invalidation accumulates exact 8-word-by-16-row pixel-page dependencies and
16-word-by-one-row palette dependencies in 4.5 KiB of dirty bitmaps. The next
eligible atlas sample invalidates affected entries before reading them, scanning
the cache once for the accumulated uploads rather than once per upload. Palette
updates do not invalidate neighboring palette rows. Command-cache invalidation
remains immediate, with equivalent vertical and palette early-outs. On the same
short profiling route, the complete tick fell from 515.5 to 485.5 milliseconds;
this is not a playable frame rate. A checked mapped-address envelope avoids
archive/tag lookups for addresses outside all read-only mappings, using eight
bytes of target metadata. Addresses inside the envelope still require exact
owner-range checks, and releasing an owner recomputes the bounds. Mapped-tag work
fell from 16.5 to 5.6 milliseconds per tick. An additional 1 KiB pointer-cache
experiment did not improve the complete tick and was removed.
The corrected horizontal display origin exposes all 320 logical columns.
The complete 320-by-224 physical image matches the framebuffer under the existing
RGB16 quantization, without discarding the formerly clipped right edge.

The one-level cartridge now uses the normal exit/free/load/enter lifecycle to
restart the first level after death or a requested level change, without loading
the unavailable hub or game-over sequence. A 1,200-tick controller stress route
captured all 1,200 frames and crossed two natural deaths, returning the player and
camera to the starting area and restoring three hit points on each restart.
The archive pool returned to seven
free blocks near the start of all three visits. Its heap high-water mark was
`0x1c8c54`, leaving 209,836 bytes below the allocation ceiling; this is not a
live-allocation or indefinite leak-freedom measurement. The longer route averages
approximately 1.56 game ticks per second. Actual level completion and the entire
level's memory requirements remain unverified; this is still not a playable demo.

Newlib is a collection of file-specific licenses, including BSD-style and
other permissive notices, not a single blanket license. Preserve its complete
`COPYING.NEWLIB` and applicable file-level notices before redistributing any
runtime or linked artifact. Libstdc++ has the GCC Runtime Library Exception
where specified upstream.

#### Headless Jaguar Emulator

For local development, extract the official Linux x64 BigPEmu 1.221 package
from [the author's download page](https://www.richwhitehouse.com/jaguar/index.php?content=download)
under `bin/Jaguar/BigPEmu/`, preserving the package's `bigpemu/` directory.
Use `GEX_BIGPEMU=/absolute/path/to/bigpemu` for another installation.
BigPEmu is an external, non-commercial-use testing tool, not a game dependency;
do not vendor it or include it in LibreGecko releases. Preserve its unmodified
`ReadMe.txt`, copyright notices, and third-party licenses.

```sh
sh tools/run_jaguar_headless.sh
# Or pass a supported homebrew image as the first argument.
sh tools/run_jaguar_headless.sh /absolute/path/to/demo.abs
```

The launcher requires Xvfb, `xvfb-run`, and `xauth`. It creates a private X11
display, forces SDL's X11/dummy-audio drivers, removes inherited X11, Wayland,
and desktop D-Bus connections, and uses an isolated runtime directory.
Configuration, temporary files, and emulator user data stay under `bin/Jaguar/`.
The native/Wine isolation regression tests also deliberately supply desktop
connection variables and verify that the launched process instead reaches
only the private 640x480 X server. They run in the SDK CTest suite when the
host has `xwininfo`, `xvfb-run`, and `xauth`. Starting the emulator without an
image verifies the emulator frontend only, not the SDK payload or game.

The official Linux 1.221 package cannot compile the read-only execution probe
with its bundled scripting toolchain. As a development-tool workaround,
extract the official Windows 1.221 package under
`bin/Jaguar/BigPEmu/Windows/` and provide Wine. The runner compiles its own
probe with that external tool under the same isolated X server policy, then
executes the portable probe module in **native Linux BigPEmu**:

```sh
SDL_AUDIODRIVER=dummy python3 tests/jaguar_sdk/run_emulator.py bin/Jaguar/sdk-smoke
```

Use `--compiler-emulator /absolute/path/to/BigPEmu.exe` for another compiler
installation, or `--compiled-probe /absolute/path/to/libregecko_probe.bigpcvm`
to reuse a module compiled for the current fixture's symbol addresses.
The runner requires a fresh guest report with CPU/GPU/DSP results `48/22/22`
and both coprocessors stopped; it does not modify guest state or accelerate
the emulated hardware. Compilation/execution logs remain in the fixture
build directory. `GEX_BIGPEMU_CONFIG` overrides the launcher's configuration
file, including relative paths. Neither emulator package nor its scripting
runtime belongs in game releases.

#### Private First-Level Cartridge

Put locally supplied `GEX.exe`, `IDL/GEX000.IDL`, `LEV/GEX001.LEV`,
`LEV/GEX002.LEV`, and `LEV/GEX008.LEV` under `bin/Jaguar/Assets`, preserving the
directories. Do not commit or distribute these files, captured textures, or
the resulting cartridge. All generated private assets must remain under the
ignored `bin/Jaguar/` directory.

```sh
python3 tools/pack_jaguar_demo.py --assets bin/Jaguar/Assets \
  --program bin/Jaguar/Debug/Gex.bin --output bin/Jaguar/Debug/Gex-private.rom
SDL_AUDIODRIVER=dummy python3 tests/jaguar_sdk/run_game.py bin/Jaguar/Debug \
  --frames 3 --timeout 180 --capture-textures
python3 tools/pack_jaguar_textures.py \
  --captures bin/Jaguar/Debug/texture-dumps --output bin/Jaguar/Debug/textures.op
python3 tools/pack_jaguar_demo.py --assets bin/Jaguar/Assets \
  --program bin/Jaguar/Debug/Gex.bin --textures bin/Jaguar/Debug/textures.op \
  --output bin/Jaguar/Debug/Gex-private.rom
SDL_AUDIODRIVER=dummy python3 tests/jaguar_sdk/run_game.py bin/Jaguar/Debug \
  --frames 90 --timeout 240 --exercise-input --capture-textures
```

The optional texture atlas replaces whole-archive nibble-swapped mirrors with
validated cartridge-native views in all four flip orientations. Frequently used
views can use exact fixed 4-bit palettes without color quantization; RGB16 views
remain available for alignment and color fallbacks. Texture capture observes live asset data,
not prerecorded game frames or gameplay states. Unseen assets retain exact
fallback rendering. Rebuild the atlas and repack after longer capture runs to
cover more animation frames.

`--capture-raw-pages` separately saves the latest retained RAM texture pages
under `raw-page-dumps/`, including pages not sampled by eligible native draws.
It reads guest memory without changing game state. Both capture modes preserve
their files on failure as well as success. Keep separate capture directories
when extending coverage: a later capture replaces the same numbered files.
Raw-only captures can be added without expanding the converted-view set:

```sh
SDL_AUDIODRIVER=dummy python3 tests/jaguar_sdk/run_game.py bin/Jaguar/Debug \
  --frames 300 --timeout 900 --stress-input --capture-raw-pages
python3 tools/pack_jaguar_textures.py \
  --captures bin/Jaguar/Debug/texture-dumps \
  --raw-captures bin/Jaguar/Debug/raw-page-dumps --output bin/Jaguar/Debug/textures.op
```

Repack the private cartridge after rebuilding its atlas. Additional
`--raw-captures` directories are merged and deduplicated. Cartridge capacity,
heap bounds, and exact rendering checks remain unchanged; observing one route
does not establish coverage of the entire level.

To require repeated natural-death recovery rather than merely reaching a frame
count:

```sh
SDL_AUDIODRIVER=dummy python3 tests/jaguar_sdk/run_game.py bin/Jaguar/Debug \
  --frames 1200 --timeout 3600 --stress-input --expect-restarts 2
```

The restart check observes live first-level gameplay with restored hit points;
it does not inject player state or change the rendering comparisons.

For the independent pixel check, configure with
`-DGEX_JAGUAR_VALIDATE_OBJECTS=ON`, rebuild and repack, then run `run_game.py`
with `--frames 3 --compare-reference`. Return that option to `OFF`, rebuild
and repack before measuring normal performance. Both modes use the same
isolated headless launcher, silent audio, and stock emulator clocks. The game
runner saves both a reconstructed framebuffer and an actual emulator-window
capture inside the build directory.

### Optional bgfx Renderer

Enable bgfx in a fresh desktop, UWP, Android, or WebAssembly build directory:

```sh
cmake --preset linux-native -B build/linux-bgfx -DGEX_ENABLE_BGFX=ON
cmake --build build/linux-bgfx
SDL_VIDEODRIVER=x11 SDL_AUDIODRIVER=dummy xvfb-run -a \
  ctest --test-dir build/linux-bgfx -R '^bgfx-renderer$' --output-on-failure

emcmake cmake -S . -B build/wasm-bgfx -G Ninja \
  -DGEX_ENABLE_BGFX=ON -DGEX_WASM_THREADS=OFF -DBUILD_TESTING=OFF
cmake --build build/wasm-bgfx --target gex_web
```

For Windows, use the `msvc` preset with a separate build directory and the same
`GEX_ENABLE_BGFX=ON` option. Native macOS builds use the same option with their
normal SDL2/Xcode configuration. The available native APIs are:

| Platform | Renderer choices (in addition to Software) |
| --- | --- |
| Linux/X11 or Wayland | Vulkan, OpenGL 4.3+ |
| Windows | Direct3D 11, Direct3D 12, Vulkan, OpenGL 4.3+ |
| UWP/Xbox | Direct3D 11 |
| Android | Vulkan, OpenGL ES 3 |
| macOS | Metal |
| WebAssembly | WebGL 2 |

The Video tab's **Renderer** option shows native API names, without middleware
branding. Changes are saved and take effect on the next application launch;
they do not replace the active renderer during gameplay or pause. Existing
settings files migrate without losing their other values.

The value defaults to the active API, including Software after fallback, then
shows the pending API after an adjustment. Reopening the menu retains that selection.

FMV playback also requires FFmpeg in the new build directory. If the native
static libraries are already installed under `build/linux-native/ffmpeg-install`,
reuse them explicitly:

```sh
cmake -S . -B build/linux-bgfx -DGEX_ENABLE_FFMPEG=ON \
  -DGEX_FFMPEG_INSTALL_PREFIX="$PWD/build/linux-native/ffmpeg-install"
cmake --build build/linux-bgfx --target gex_desktop gex_fmv_test
```

Check that configuration reports FMV playback enabled. Enabling bgfx alone does
not provide a movie decoder.

The performance overlay is drawn through bgfx after image filtering. Debanding,
Scale2x/xBRZ upscaling, and nearest/bilinear/sharp-bilinear display scaling run
in GPU passes on desktop and WebGL 2; software fallback retains its CPU filters.
Normal GPU presentation performs no framebuffer readback.

The initial default tries available native APIs until initialization succeeds
and the required capabilities are present: at least 2048-pixel textures, five
texture samplers, sixteen views, two vertex attributes, sampled RG8/RGBA8
textures, and RGBA8 render targets. It performs no startup rendering test or
performance benchmark. An unavailable selected API also falls back through the
remaining native choices, then to Software if none is usable. Software selections
remain explicit. Serial and threaded WebAssembly use the same main-thread
renderer.

An explicit `-DGEX_RENDERER_BACKEND=SOFTWARE` remains supported even with bgfx
included. Existing CMake caches retain that selection; remove the cached
`GEX_RENDERER_BACKEND` value or use a fresh directory to adopt the new default.
Initialization failure falls back to SDL/software rendering. Linux supports
native Wayland and X11 windows without forcing a different SDL video driver.
Wayland OpenGL uses EGL and requires the system Wayland EGL library.
Native Wii U and the other console backends retain their existing renderers.

Software names the game rasterizer, not SDL's presentation API; MangoHud can
report OpenGL even when the Renderer value correctly shows Software.

UWP uses SDL's CoreWindow handle rather than a desktop HWND. Its dependencies
use the UWP API family and dynamic CRT; C++/CX remains confined to the existing
SDL/bootstrap code. To include bgfx in an existing UWP build:

```sh
cmake --preset uwp -DGEX_ENABLE_BGFX=ON -DGEX_RENDERER_BACKEND=BGFX
cmake --build --preset uwp --target uwp-package
```

Android Gradle builds include bgfx and select it by default in fresh native
caches. Install SDK CMake `3.31.6` and prepare the host shader compiler below
before building, or let the build prepare it automatically. Direct NDK CMake
builds can explicitly select `GEX_RENDERER_BACKEND=SOFTWARE`.

Android and UWP release GPU resources synchronously before SDL suspends the
app or destroys the native window surface. Foreground handling reacquires the
native handle and reconstructs textures, the held frame, and pause state from
owned CPU data, without steady-state GPU readback. Native window handles are
borrowed from SDL; bgfx alone owns the graphics context. Build/package checks
do not establish physical Android or Xbox rendering or suspension behavior.
Android windows enable `SDL_HINT_VIDEO_EXTERNAL_CONTEXT` before creation to
prevent SDL from implicitly creating a competing EGL surface. The build stages
a marked SDL2 adaptation under the build directory that honors that hint on
surface changes and acknowledges GPU release after the synchronous background
event, retaining SDL's surface-destruction handshake. It does not modify the SDL2 checkout, and
ordinary SDL/software context handling remains unchanged.

Configuration downloads pinned bgfx, bx, bimg, and bgfx.cmake archives.
Only bgfx and its adapter require C++20; the game core remains C++17.
Matching GLSL, ESSL, Direct3D, Metal, and SPIR-V shaders are compiled and embedded
at build time as required by each platform. Cross-builds need a native
host `shaderc`; `GEX_BGFX_SHADERC` can select an existing executable. Otherwise
the build prepares one automatically, or reuses `build/bgfx-host`. To prepare
it explicitly:

```sh
cmake -S cmake/bgfx-host -B build/bgfx-host -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/bgfx-host --target shaderc --parallel 4
```

Generating Direct3D shaders on Linux also requires Wine: the host tools use
upstream's D3D4Linux helper with the native D3DCompiler DLL, not Wine's incomplete
builtin compiler. These compiler tools and DLLs are not game runtime dependencies.
All generated shaders and tools stay under the build directory.

GPU presentation does not control game speed: bgfx retains the software
renderer's 30 Hz simulation deadlines and optional 60 Hz midpoint presentation,
independently of VSync or display refresh rate. Dreamcast retains its separate
hardware-paced schedule.

The synthetic fixture checks strict GPU/software pixels, rotated/flipped quads, filters, pause/freeze,
backdrops, loading cards, suspend/resume (including frozen frames with pending
VRAM changes), and default SDL binding without retail assets. Browser
coverage additionally exercises context restoration during pause/freeze and
game pacing through the browser's asynchronous waits:

```sh
# Linux native Wayland: explicit API matching, then game-window startup/resize.
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=wayland build/linux-bgfx/gex_bgfx_test 4
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=wayland build/linux-bgfx/gex_bgfx_test 1
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=wayland build/linux-bgfx/gex_bgfx_test 4 --window
# Verify 30 simulation ticks per second with VSync disabled and enabled.
SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=wayland build/linux-bgfx/gex_bgfx_test 4 --pacing

cmake --build build/wasm-bgfx --target gex_bgfx_web_test
# Requires the Playwright Node package and an installed Chromium executable.
NODE_PATH=/path/to/playwright/node_modules \
  node tests/bgfx_browser.cjs build/wasm-bgfx
```

The optional Android fixture is compiled into a separate test library and adds
a test activity only when requested; normal APKs contain neither. With a
running x86-64 emulator, build and run it without importing retail files:

```sh
(cd android && ./gradlew assembleDebug -PbgfxTests=true -PbgfxTestAbi=x86_64)
python tests/bgfx_android.py bin/Android/gex-bgfx-test.apk --serial emulator-5586
# Explicit Vulkan or OpenGL ES; mismatched fallback does not count as a pass.
python tests/bgfx_android.py bin/Android/gex-bgfx-test.apk --serial emulator-5586 --api 4
python tests/bgfx_android.py bin/Android/gex-bgfx-test.apk --serial emulator-5586 --api 2
```

Omit `bgfxTestAbi` to build the standard ARM ABIs for an explicitly selected
test device. The runner checks exact pixels and backgrounds/foregrounds the
activity to exercise native-surface destruction and reconstruction. It
installs the test APK over `com.gex.port`, so use a dedicated emulator/device.
Android disables Vulkan debug object names to avoid an emulator driver metadata
crash; Debug assertions and strict pixel comparisons remain enabled. Backbuffer
formats negotiated during initialization are retained for reset and recovery.

The pinned runtime libraries [bgfx](https://github.com/bkaradzic/bgfx),
[bx](https://github.com/bkaradzic/bx), and [bimg](https://github.com/bkaradzic/bimg)
use BSD-2-Clause notices; [bgfx.cmake](https://github.com/bkaradzic/bgfx.cmake)
uses CC0. Exact revisions are recorded in `cmake/bgfx-dependencies.cmake`.
Keep their upstream license files with redistributed builds.
Unused Apache-2.0 ASTC encoder sources are excluded from the runtime bimg target.
Shader compiler dependencies are host-only. The Linux host adapter D3D4Linux
uses WTFPL-2.0; Microsoft compiler licensing still applies to its DLL.
Filter shaders implement the existing LibreGecko CPU filter algorithms and
retain their GPL-2.0-or-later provenance and guest(r)/xBRZ attribution.

### Desktop & Headless (CMake Presets)

For the Windows preset, set up the [SDL2 source checkout](#sdl2-source-checkout) first.
Desktop Windows builds that previously selected `WIN32` should use the `msvc` preset or set `GEX_PLATFORM_BACKEND=SDL2`.

```sh
# 64-bit native Linux (SDL2)
cmake --preset linux-native
cmake --build --preset linux-native
SDL_AUDIODRIVER=dummy ctest --preset linux-native

# Linux headless backend (no SDL2 or X11)
cmake --preset linux-null
cmake --build --preset linux-null
SDL_AUDIODRIVER=dummy ctest --preset linux-null

# 32-bit Linux with alignment sanitizer
cmake --preset linux-alignment
cmake --build --preset linux-alignment
SDL_AUDIODRIVER=dummy ctest --preset linux-alignment

# 64-bit Windows (MSVC, static SDL2 and CRT)
cmake --preset msvc
cmake --build --preset msvc

# 64-bit Windows release without test executables
cmake --preset msvc-release
cmake --build --preset msvc-release
```

The MSVC executables are `build/msvc-x64/Gex.exe` and
`build/msvc-x64-release/Gex.exe`. Desktop uses `/MT`; UWP uses `/MD` for
C++/CX compatibility. Their FFmpeg libraries must therefore be built separately.
`msvc-release` shares the desktop dependency prefix. The older `mingw` and
`mingw-release` presets still build with their original toolchain.

### MSVC Through the AUR on Arch Linux

Review and install `msvc-wine-git` using your AUR helper. It installs genuine
Microsoft tools and SDK files under `/opt/msvc`; it does not replace any
historical compiler wrapper named `cl` on your `PATH`. Microsoft licensing
terms apply to the toolchain and redistributables.

From the repository root, isolate Wine and temporary compiler files:

```sh
yay -S msvc-wine-git
mkdir -p build/msvc-wine/tmp
export TMPDIR="$PWD/build/msvc-wine/tmp"
export WINEPREFIX="$PWD/build/msvc-wine/prefix"
export WINEDEBUG=-all

# Required additionally for UWP's C++/CX compiler.
WINETRICKS_CACHE="$PWD/build/msvc-wine/cache" winetricks -q dotnet48
wine winecfg -v win10

# Use a clean, unconfigured FFmpeg 7.1.x release source tree.
sh tools/build_windows_ffmpeg.sh /path/to/FFmpeg-7.1.1 desktop
sh tools/build_windows_ffmpeg.sh /path/to/FFmpeg-7.1.1 uwp
cmake --preset msvc
cmake --build --preset msvc
cmake --preset uwp
cmake --build --preset uwp
```

Install `winetricks` if needed for UWP; desktop compilation does not require
.NET. Do not run its runtime installation concurrently with compiler or test
processes in the same prefix. Only stop a Wine server when its selected
`WINEPREFIX` belongs to the task, never a shared/default prefix.

The project toolchains perform real compiler checks. Response files avoid
Windows' command-line length limit; generated MASM storage retains the same
zero-initialized spans and alias offsets as other targets. Override the CMake
cache variable `GEX_MSVC_ROOT` and the build helper's environment variable of
the same name for a nondefault installation.

The minimal FFmpeg configuration retains AVI, Indeo 3, Cinepak, and PCM
decoding, without GPL/nonfree components. Its five static COFF archives keep
FFmpeg's `lib*.a` filenames; CMake also accepts `*.lib`. Preserve LGPL notices,
matching source, and relinking materials when distributing static builds.

Run Windows tests silently in the isolated prefix:

```sh
WINEDLLOVERRIDES="winepulse.drv=d;winealsa.drv=d" \
PULSE_SERVER=/dev/null PIPEWIRE_REMOTE=nonexistent \
SDL_AUDIODRIVER=dummy ctest --preset msvc --no-tests=error
```

On native Windows, the same presets use the active Developer Command Prompt,
without Wine. The FFmpeg helper needs a POSIX shell and make with MSVC's
`cl`, `link`, and `lib` on `PATH`; set `MSVC_BIN` to their directory.

### SDL2 Source Checkout

Windows, Android, macOS, and the Linux AppImage build SDL2 from source, not from an installed SDL2 library.
On a fresh checkout, run this once from the repository root:

```sh
git clone --depth 1 --branch release-2.32.8 https://github.com/libsdl-org/SDL.git third_party/SDL2
```

If that directory already exists, do not overwrite it. An alternate SDL2 source
tree can be passed with `-DSDL2_SOURCE_DIR=/absolute/path/to/SDL` when configuring
CMake (through the native CMake arguments in `android/app/build.gradle.kts` for
Android). The SDL2 tree is ignored by Git, not included in the clone.

### Linux AppImage (x86-64)

Set up the SDL2 source checkout above and install the Linux build dependencies
(including X11 headers), `file`, and `desktop-file-utils`. Put
[`appimagetool`](https://github.com/AppImage/appimagetool/releases) on `PATH` or
pass its absolute path as `-DGEX_APPIMAGETOOL=/path/to/appimagetool`.

```sh
cmake --preset linux-appimage
cmake --build --preset linux-appimage
./build/linux-appimage/appimage/Release/Gex-x86_64.AppImage
```

The preset builds SDL2 statically. The AppImage still uses the host's glibc,
C++ runtime, X11 libraries, and display/audio drivers. Build on the oldest
distribution you intend to support; the package does not lower the binary's
runtime requirements. On a system without FUSE, launch with
`--appimage-extract-and-run`.

If linking optional static FFmpeg, set `GEX_APPIMAGE_FFMPEG_LICENSE` to the
license file for that build. To package without downloading the AppImage runtime
during the build, pass `-DGEX_APPIMAGE_RUNTIME=/path/to/runtime-x86_64`.
Retail assets are not included: import them at first launch or pass
`--assets-dir /path/to/Gex` as usual.

### Other Platforms

Run the commands below from the repository root. Set `ANDROID_HOME` to the
Android SDK path or configure `sdk.dir` in your local `android/local.properties`.
The UWP preset uses MSVC and `CMAKE_SYSTEM_NAME=WindowsStore`, not MinGW.

```sh
# macOS (on macOS)
cmake -S . -B build/macos -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/macos --target gex_desktop

# Windows / Xbox (UWP)
cmake --preset uwp
cmake --build --preset uwp

# WebAssembly (Emscripten): build both artifacts in separate directories
emcmake cmake -S . -B build/wasm-threaded -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build/wasm-threaded --target gex_web
emcmake cmake -S . -B build/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DGEX_WASM_THREADS=OFF
cmake --build build/wasm --target gex_web

# Android APK (arm64-v8a + armeabi-v7a)
(cd android && ./gradlew assembleRelease)

# Dreamcast (KallistiOS)
git submodule update --init -- third_party/libmpeg2
. /opt/toolchains/dc/kos/environ.sh
cmake --preset dreamcast
cmake --build --preset dreamcast
```

UWP shares SDL2 video, input, haptics, PCM output, and timers. SDL2's WinRT
bootstrap owns the CoreWindow lifecycle; the thin UWP glue retains native
asset import into `LocalFolder/Gex` and saves/settings in `LocalFolder`.
Suspension is handled synchronously with an SDL event watch, because WinRT
event pumping can block until resume. Desktop-only window controls and the
desktop touch-device probe are excluded.

With `openappx` installed, create a checked unsigned UWP package:

```sh
cmake --preset uwp \
  -DGEX_UWP_FFMPEG_LICENSE=/path/to/FFmpeg-7.1.1/COPYING.LGPLv2.1
cmake --build --preset uwp --target uwp-package
```

The output is `bin/UWP/Release/Gex-x64-unsigned.appx`. The target stages
only the built executable/WinMD, manifest, named logos and license notices,
and requires openappx validation and inspection to pass before replacing
the output. It includes no retail assets and does not sign or deploy.
FFmpeg-disabled builds do not require `GEX_UWP_FFMPEG_LICENSE`.

The manifest requires Microsoft's
`Microsoft.VCLibs.140.00` x64 framework, version `14.0.33519.0` or newer,
which supplies the `_app.dll` CRT imports. Do not copy desktop CRT DLLs.
Supply that UWP framework dependency and
a signing certificate whose publisher matches `CN=LibreGecko`; do not include
retail assets. Compilation or Wine execution does not validate UWP deployment:
package installation, suspend/resume, input, audio, and persistence must be
checked on Windows or Xbox. Native openappx packing does not require Wine or
the SDK's MakeAppx; signing remains a separate authorized operation. See the
[packaging guide](agents/release-and-packaging.md#msvc-uwp-packaging).

To sign using the existing LLVM-era development certificate, run
`cmake --build --preset uwp --target uwp-sign`. This uses native
osslsigncode and writes `bin/UWP/Release/Gex-x64-dev-signed.appx` only
after certificate-pinned verification and signed-archive checks pass.
It reuses `bin/Xbox/GexDev.{pfx,cer}`; no key is generated or bundled.
For encrypted PFX files, use the `GEX_UWP_PFX_PASSWORD` environment variable.
This development certificate must be trusted on the target; no timestamp
or device deployment is performed.

### Wii / Wii U Wii Mode

Build the minimal static FFmpeg decoder from an unmodified FFmpeg 7.1.1 source
tree first. This enables playback of the original retail AVI files, including
audio; no movie conversion is required.

```sh
sh tools/build_wii_ffmpeg.sh /path/to/FFmpeg-7.1.1
sh tools/build_ogc_sdl2.sh wii
cmake --preset wii
cmake --build --preset wii
```

The `gex_wii` target produces `build/wii/Gex.elf` (including debug symbols)
and `build/wii/boot.dol`. The preset uses the official devkitPro Wii CMake
toolchain and the software renderer; GX presents the RGB555 framebuffer
through a nearest-filtered RGB565 texture. It does not use or change the
Dreamcast renderer.

Input and PCM output use the shared SDL2 backend without initializing SDL
video. `build_ogc_sdl2.sh` downloads SDL 2.28.5 and the pinned official
devkitPro OGC patch, verifies their hashes, and installs a static
input/audio-only build privately under `build/wii/sdl2-install`.
It does not modify the installed SDK or `third_party/SDL2`.
`GEX_OGC_SDL2_PREFIX` can select another compatible SDL2 installation.
Native GX presentation, VSync, FAT bootstrap, and timers remain unchanged.
SDL owns controller scanning and streams the common 22050 Hz stereo mixer
through AESND, replacing the former ASND output and CPU resampler.
The build helper applies `tools/patches/sdl2-ogc-double-buffer.patch` to
reduce the official driver's queue from four to its supported minimum of
two 1152-frame buffers at 22050 Hz. Total buffer capacity is about 104 ms,
down from 209 ms; the former ASND backend used about 85 ms.
These are queue capacities, not measured input-to-sound latency; confirm
latency, underrun behavior, and resampling quality on hardware.

For the Homebrew Channel, copy the DOL to `sd:/apps/gex/boot.dol` and place
your own retail files in this layout:

```text
apps/gex/
  boot.dol
  Gex/
    GEX.exe
    IDL/
    LEV/
    SFX/
    MUS/
    VFX/
    AVI/
```

`MUS/`, `VFX/`, and `AVI/` are optional, but needed for music, voices, and
movies respectively. Copy the original `GEX000.AVI`, `GEX001.AVI`, and
`GEX002.AVI` into `AVI/`; no transcoding is required.
The startup search order is `sd:/apps/gex/Gex`, `usb:/apps/gex/Gex`,
`sd:/Gex`, then `usb:/Gex`. A loader can instead supply
`--assets-dir sd:/path/to/Gex` and optionally `--skip-intro`. Saves and
settings use the selected retail directory, which must be writable;
they are `gex_save.bin` and `gex_settings.bin`. No retail files are build
inputs or included in the DOL.

Controller adapters support GameCube, Classic Controller, sideways Wii
Remote, and Wii Remote with Nunchuk. A connected Wii Remote takes precedence
over the GameCube controller in the same slot. Home exits; GameCube uses
Z+Start. Plus/Start pauses.

The Nunchuck profile defaults to Nunchuk stick and Wii Remote D-pad for movement
and menu navigation, A for jump/confirm, B for run/back, Z for whip, and C for
lash. Each controller family has independently saved bindings and stick
settings. Older untouched Nunchuk defaults upgrade to this layout; custom
bindings and tuning are preserved. Sideways Wii Remote uses its rotated
D-pad for movement and 2/A/B/1 for jump/lash/run/whip under these defaults.

The console's video mode and configured TV aspect are respected. Video
options expose original, 16:9, and display aspect, the shared framerate
setting, and the performance overlay. Desktop filters and output modes are
not exposed. Company-logo and intro playback, plus level and map hints,
remain configurable. Missing optional movies do not block gameplay.
Movies preserve their own aspect ratio independently of the gameplay
aspect setting. Real Wii and Wii U Wii-mode compatibility, listening quality,
and sustained hardware framerate still require console testing.

#### Isolated Headless Dolphin Smoke

Install Dolphin (`dolphin-emu`), Xvfb, host GDB with PowerPC and Python
support, and Pillow for GX screenshots. Supply a private FAT32 SD image
containing the retail layout above:

```sh
python tools/wii_dolphin_smoke.py --sd-image bin/Wii/Debug/dolphin/sd.raw
python tools/wii_dolphin_smoke.py --sd-image bin/Wii/Debug/dolphin/sd.raw --controller nunchuk
```

The runner copies the image into a unique directory under `bin/Wii/Debug`,
creates a private Dolphin profile and Pipe controller, and launches a
hidden OGL session through its own Xvfb. It mutes host output, uses the
ordinary CPU clock and memory checks, and cleans up only its own processes.
`--cpu interpreter` selects the interpreter instead of JIT; neither mode
overclocks the emulated Wii.

The smoke route uses real emulated controller input for title/hub navigation,
movement, jumping, pause/resume, and shutdown. It captures CPU and GX
screenshots and non-silent native stereo PCM, verifies music progress, and
checks save/settings round trips on the copied FAT image. The Nunchuk
variant additionally checks all requested face/shoulder mappings through
the real input-capture API and uses the emulated Nunchuk stick for movement.
Debugger calls to persistence APIs verify storage, not the save-menu UX.
Artifacts and logs stay in the reported run directory; do not distribute
the retail-containing SD image.

#### Wii Dependency Notices

The verified SDK uses devkitPPC r51, libogc 3.2.1, and libfat-ogc 2.1.0-4.
No third-party source is vendored by this target. Preserve the exact SDK
sources and notices when distributing statically linked binaries:

| Component | Purpose | Applicable upstream terms |
| --- | --- | --- |
| [libogc 3.2.1](https://github.com/devkitPro/libogc/tree/v3.2.1) | GX, VI, controllers, threads, and hardware services | Main [LICENSE](https://github.com/devkitPro/libogc/blob/v3.2.1/LICENSE): zlib-style terms and BSD-2-style RTEMS portions; retain component notices. |
| [SDL 2.28.5](https://github.com/libsdl-org/SDL/tree/release-2.28.5) with the [official devkitPro OGC patch](https://github.com/devkitPro/pacman-packages/tree/03d0d7cc1d81b1a544f00b04fc748f0b8474d107/wii/SDL2) | Shared controller/event handling and PCM output | SDL core uses zlib terms; the OGC patch also contains LGPL-2.1-or-later files. Preserve source notices and provide applicable corresponding source and static-link relinking materials. No SDL video or OpenGX is linked. |
| [AESND](https://github.com/devkitPro/libogc/blob/v3.2.1/gc/aesndlib.h) | SDL DSP stereo PCM streaming | Hermes' BSD-3-clause-style notice in `aesndlib.h`. |
| [wiiuse](https://github.com/devkitPro/libogc/blob/v3.2.1/wiiuse/license_libogc.txt) | Wii Remote and extension support | GPLv3 with the libogc-specific independent-module linking exception in section 18. Retain the full license/exception and provide applicable corresponding source; this is not covered solely by libogc's main zlib notice. |
| [libdvm 2.1.0](https://github.com/devkitPro/libdvm/tree/v2.1.0) | `libfat-ogc` compatibility API and FAT device/volume management | [ZPL-2.1](https://github.com/devkitPro/libdvm/blob/v2.1.0/COPYING), copyright fincs/devkitPro. Binary redistributions reproduce its notice, conditions, and disclaimer; modifications require prominent change notices. |
| [fatfs-mod 0.15.3](https://github.com/devkitPro/fatfs-mod/tree/v0.15.3) | FAT filesystem implementation inside the installed `libfat.a` | ChaN's permissive source-notice license in [`source/ff.c`](https://github.com/devkitPro/fatfs-mod/blob/v0.15.3/source/ff.c) and `ffunicode.c`. |
| [FFmpeg 7.1.1](https://github.com/FFmpeg/FFmpeg/tree/n7.1.1) | Original AVI video and PCM decoding, colour conversion, and audio resampling | LGPL-2.1-or-later for this minimal configuration, without GPL, nonfree, or version-3 components enabled. Retain its license notices and provide corresponding source and relinking materials for static binary distribution. |

The installed `libfat-ogc` package is the libdvm/FatFs implementation, not
the historical libfat source: do not substitute the latter's license.
devkitPPC's linked GCC runtime and newlib also retain their own runtime
exceptions and per-component notices. This table is an inventory for the
verified SDK, not a substitute for shipping the required license texts
and corresponding source with a public binary release.

### Native Wii U (Experimental)

This is a native CafeOS application, not the Wii-mode DOL. It uses official
devkitPro SDL2 for GX2 presentation, GamePad/Pro/controller input, audio, and
application lifecycle handling; the software renderer and game remain shared.

```sh
export DEVKITPRO=/opt/devkitpro
# Use an unmodified FFmpeg 7.1.1 source tree; this builds only the original AVI decoders.
sh tools/build_wiiu_ffmpeg.sh /path/to/FFmpeg-7.1.1
cmake --preset wiiu
cmake --build --preset wiiu -j4
```

Raw outputs are `build/wiiu/Gex.elf` and `build/wiiu/Gex.rpx`. The WUHB
package is written to `bin/WiiU/<configuration>/Gex.wuhb`
(`bin/WiiU/RelWithDebInfo/Gex.wuhb` with the preset above) and contains no
retail files. Place the user's retail directory, including
`GEX.exe`, under SD `wiiu/apps/gex/Gex/` or `Gex/`. wut mounts the card at
`/vol/external01`; saves/settings default to the selected retail directory.
Movie playback uses the minimal static FFmpeg build when its five archives
are available. Output remains fullscreen even with desktop settings files.

The WUHB uses the existing character-and-gradient app artwork; `wuhbtool`
resizes it to **128×128**. Startup artwork comes from the supplied
`assets/wiiu/splash.png` banner for the **1280×720 TV splash** and
`assets/wiiu/drc-splash.png` for the **854×480 DRC/GamePad splash**.
Both images retain their original size and pixels and are bundled through the native
`wut_create_wuhb` helper's `TVSPLASH` and `DRCSPLASH` arguments.

Controls have separate **Controller** and **Nunchuck** tabs. Controller bindings
apply to the GamePad and all other devices except Wii Remote + Nunchuck.
Its default gameplay face buttons are B for jump, Y for whip, A for lash,
and X for run; A/B menu confirm/back remain unchanged. Nunchuck defaults
match Wii: A for jump, B for run, Z for whip, and C for lash.
Connected devices can provide input without disconnecting the GamePad;
binding capture is restricted to the selected profile. Existing saved
bindings are preserved; use **Reset defaults** in Controller to apply the
new gameplay layout to an existing settings file.

Sharp bilinear uses an RGBA intermediate render target on Wii U to match
GX2 colour-buffer writes, while CPU framebuffer uploads remain ARGB.
Debanding and xBRZ obtain the native core count through `OSGetCoreCount`
and can use the caller plus two persistent helpers. devkitPPC's
`std::thread::hardware_concurrency()` returns zero; relying on it previously
disabled filter workers. Filter mathematics and quality are unchanged.
Actual sustained performance still requires hardware measurements.

#### Native TV output and analog scaling

The current SDL2 Wii U backend follows the system TV mode, allocates scan
buffers for it, and presents to both TV and GamePad. Its SDL display-mode
and window-size setters are no-ops: requesting another SDL resolution does
not switch the physical signal. Game image-fit settings affect rendering
inside that output, not the scan mode.

Native wut exposes `AVMSetTVScanResolution`, port/aspect-ratio controls,
`AVMSetTVUnderScan` (values below `0x15`), and `GX2SetTVScale`.
Thus a per-game output/scaling implementation is possible in principle,
including analog ports, but would need cable-compatible modes, checked
return values, scan-buffer recreation, and restoration on exit and lifecycle
transitions. It should not write persistent AVM system configuration.
The documented resolution enum includes 480i/480p and PAL 576i/576p,
but not 240p; these declarations do not prove every port supports every mode.
Composite/SCART and component constraints must be verified on hardware.
PAL/50 Hz mode reporting also has documented AVM getter limitations;
SDL currently advertises 60 Hz and does not explicitly handle 576i.
No physical output changes are made by this port.

CafeOS cannot load the scaler's native compiler TLS relocations. Wii U
instead uses SDL TLS, including explicit cleanup for C++ worker threads.
`sdl-thread-local-filters` exercises that path on desktop, checking isolation,
destructors, native core-count selection, and serial/parallel pixel equality.
The optional `gex_wiiu_video_test` target builds a synthetic, retail-free RPX
checking nearest/sharp-bilinear primary colours and native serial/parallel
debanding/xBRZ equality. Wii U PAL compilation disables
if-conversion, preserving reference-count checks as branches and traps rather
than conditional `tw` instructions that Cemu misinterprets as breakpoints.

```sh
python tools/wiiu_cemu_smoke.py --sd-image bin/Wii/Debug/dolphin/sd.raw
```

The runner requires Cemu, GDB with PowerPC/Python support, Xvfb, xdotool,
mtools, and Pillow. It creates an isolated, muted profile under
`bin/WiiU/Debug`, forces X11 inside Xvfb, and removes Wayland environment
variables so no window appears on the user's desktop. It checks SDL frames,
GamePad title-to-hub input, SD settings persistence, and engine/audio/TLS
cleanup before entering SDL's video shutdown. It runs the interpreter, not a
performance benchmark. Cemu 2.6's ProcUI exit loop does not complete the SDL
return-to-menu handoff; physical hardware must verify that handoff, suspend/
resume, audio quality, movie playback, and sustained gameplay.

New linked dependencies are [wut](https://github.com/devkitPro/wut/blob/master/LICENSE.txt)
and SDL2 (both zlib-style licenses; retain their component notices).
The installed SDL2 notice is
`$DEVKITPRO/portlibs/wiiu/share/licenses/SDL2/LICENSE.txt`.
The minimal FFmpeg configuration retains the LGPL-2.1-or-later obligations
listed above, including corresponding source and static relinking materials.
wut-tools is a GPLv2 host packaging tool, not bundled runtime code.
Retain the devkitPPC/newlib runtime notices as for Wii.

### GameCube (Initial Bring-up)

```sh
sh tools/build_ogc_sdl2.sh gamecube
cmake --preset gamecube
cmake --build --preset gamecube -j4
```

Outputs are `build/gamecube/Gex.elf` and `boot.dol`. This target shares Wii's
GX 240p display, SDL2 GameCube input and AESND-backed audio, and FAT storage, with Wii Remote
and Wii configuration calls compiled out. It uses the existing GameCube
bindings and exits with Z + Start.

Retail files are read from `apps/gex/Gex/` or `Gex/` on a libfat SD adapter
mounted as `carda:`, `cardb:`, or `sd2:`. Saves/settings use that FAT volume.
Memory-card save support and FMV are not implemented in this initial target;
company-logo/intro options are hidden and startup movies are skipped.
The linked SDL2/libogc/AESND/libfat dependencies retain the applicable Wii notices
above; the GameCube target does not link wiiuse or FFmpeg.

The DOL cross-build is verified, not full-game compatibility. Standard
Dolphin does not emulate an SD Gecko/SD2SP2 EXI adapter, so the Wii SD-image
runner cannot establish GameCube retail loading. Physical hardware must
verify adapter compatibility, level-loading heap pressure within 24 MB main
RAM, frame pacing, and shutdown. Do not increase emulated RAM or overclock
to substitute for these checks.

### Hosting the Web Build

Stage the contents of `web/`, `gex_web_threaded.js` and `gex_web_threaded.wasm` from
`build/wasm-threaded`, and `gex_web.js` and `gex_web.wasm` from `build/wasm`
in the same directory. Include any additional worker JavaScript files emitted
by the Emscripten SDK. Do not copy the user's game files into the web build.

Serve the page and its same-origin assets over HTTPS (or `localhost`) with
`Cross-Origin-Opener-Policy: same-origin` and
`Cross-Origin-Embedder-Policy: require-corp`. `web/_headers` supplies these on
hosts that support that file; configure the headers on other servers. The
page prefers the threaded build when it is cross-origin isolated, the browser
supports shared memory and `Atomics.waitAsync`, and it reports more than one
logical CPU. Otherwise it loads the serial build, including on hosts without
the isolation headers.

For GitHub Pages, set **Settings > Pages > Source** to **GitHub Actions**,
then run **Deploy WebAssembly to GitHub Pages** on `main`. Subsequent pushes
to `main` rebuild and deploy the site. The workflow publishes the
single-threaded runtime with FFmpeg for retail AVI playback, the web frontend,
and matching FFmpeg source and license notices. Import your own `AVI` folder
alongside the other game files to see the movies. Standard GitHub Pages does
not apply `web/_headers`. Deployment is gated on a public
repository so the matching source revision linked in `SOURCE.txt` is
accessible to visitors.

If bundling FMV playback, build static FFmpeg separately for each variant.
Use `-pthread` in the FFmpeg compile and link flags for the threaded variant
to enable Wasm atomics; FFmpeg's own decoder threads need not be enabled.
Point `GEX_EMSCRIPTEN_FFMPEG_PREFIX` at the matching install for each build
(by default, each build directory's `ffmpeg-install`). Serial FFmpeg archives
cannot be linked into the threaded artifact.

### Private Dreamcast Disc Image

Rebuild the CDI after rebuilding `gex_dc.elf`; CMake does not update an
existing disc image. With `mkdcdisc` and a local retail folder:

```sh
retail=/path/to/retail/Gex
mkdir -p bin/DC/Release
TMPDIR="$PWD/bin/DC/Release" mkdcdisc -N -n Gex \
  -e "$PWD/build/dreamcast/gex_dc.elf" -f "$retail/GEX.exe" \
  -d "$retail/IDL" -d "$retail/LEV" -d "$retail/SFX" \
  -d "$retail/MUS" -d "$retail/VFX" -o "$PWD/bin/DC/Release/disc.cdi"
```

Omit the `MUS` and `VFX` arguments if those optional folders are absent.
To include converted movies, pass `-d /path/to/converted/AVI`. The original
`GEX.exe` must be on the disc; old `DATA/*.BIN` extracts do not replace it.
Keep this disc private because it contains retail assets.

For a browser-operated build, upload [the Colab notebook](../tools/dreamcast_cdi_colab.ipynb)
using **File > Upload notebook** and supply your own retail `gex.zip`. The
notebook downloads `gex_dc.elf` from the latest public GitHub release and
checks its size and GitHub-reported SHA-256 digest. The latest release must
include this file. Colab processes the files in its hosted runtime and
exposes `disc.cdi` in the Files sidebar for private download.

When publishing a release, attach the retail-data-free Dreamcast executable
as `gex_dc.elf` to the release designated **Latest**, with its matching
corresponding source available. Attach the ELF, not a CDI or retail assets.

Dreamcast's **Video > Refresh rate** defaults to **60Hz**. On RGB/SCART and
composite/RF, **50Hz** selects the PAL low-resolution mode. The change is
saved to the VMU when leaving Options and takes effect when the game
restarts. On TV cables, hold **Y** on the first controller while the game
starts to force **50Hz**, or **X** to force **60Hz**. If both are held, **X**
wins. If a Gex save file already exists on the active VMU, the shortcut
updates its saved refresh rate. Otherwise it applies only to that boot and
does not create a save file. VGA stays at 60Hz and already
outputs a hardware line-doubled 480p signal from the 320x240 framebuffer.
Interlaced TV modes instead need a different framebuffer and renderer setup;
there is no TV line-doubling toggle.

## Required Retail Game Files

Supply your own legal copy of the Windows 95 release of **Gex**. The
known-good retail `GEX.exe` has this SHA-256 fingerprint:

```text
e1fd63ecb09fca29d63286e22447752dcb120d7e682f8759d1021776f7698b86
```

If startup reports `retail data checksum differs`, hash the original
`GEX.exe` in the selected asset folder, not the port's `Gex.exe`. Use
`sha256sum GEX.exe` on Linux, `shasum -a 256 GEX.exe` on macOS, or
`Get-FileHash .\GEX.exe -Algorithm SHA256` in PowerShell. A different hash
identifies a file other than the known-good revision; it does not by itself
prove that the port will reject it. The loader checks startup data at runtime,
not the SHA-256 of the whole file. If the hash matches, confirm you selected the
right folder and inspect the first startup error for a missing or unreadable file.

The folder must contain:

- `GEX.exe` (read for metadata and tables, never executed)
- `SFX/GEX.SFX`
- `IDL/GEX000.IDL`
- `LEV/`

Keep `MUS/` for music and `VFX/` for voice clips. For movies, keep
`AVI/GEX000.AVI`, `AVI/GEX001.AVI`, and `AVI/GEX002.AVI`. FFmpeg-enabled builds
can play the retail AVI files; builds without a movie backend skip playback.
Dreamcast uses a separate player that looks under `/cd/AVI/` for corresponding
`.M1V` video and raw 22,050 Hz signed 16-bit little-endian PCM audio. `.PCM`
alone plays as mono. For stereo, put the left channel in `.PCM` and the right
channel in a matching `.PCR` file of the same size. The Colab builder splits
stereo sources automatically. Older Dreamcast executables ignore `.PCR`;
rebuild the disc with a stereo-capable `gex_dc.elf` to hear both channels.

## Running `Gex`

### First-Launch Automatic Setup

Simply run `gex` on Linux (or `Gex.exe` on Windows / `Gex` on macOS). If game assets are not yet present, the launcher prompts you to select your original Gex installation folder, validates the required files (reporting any missing entries), and copies them into the local asset directory:

```sh
./build/linux-native/gex
```

On Linux, the native folder picker uses `zenity`, `kdialog`, or `yad`. If none of those are installed, pass `--assets-dir` directly.

Desktop setup normally copies the files to a `Gex/` subfolder of the
application data directory: `$XDG_DATA_HOME/gex` (or `~/.local/share/gex`)
on Linux, `%APPDATA%\gex` on Windows, or `~/Library/Application Support/Gex`
on macOS. The launcher can also use a `Gex/` folder next to the port executable.
Do not copy or rename the port executable over the retail `GEX.exe`.
Android, WebAssembly, UWP, and Dreamcast use
[platform-specific entry points and setup](agents/platforms.md#existing-platform-matrix).

### Explicit Asset Directory

You can point directly to an existing retail Gex folder without copying:

```sh
./build/linux-native/gex --assets-dir /path/to/Gex
```

### Headless Retail Boot Test

Use the [headless boot fixture](testing.md#headless-retail-boot-fixture-gex_boot_test)
to verify title-to-hub startup with a local retail `GEX.exe` and isolated save
and settings files.

### Default Keyboard Controls

These controls also work on UWP (Windows/Xbox) and with a Maple keyboard on
Dreamcast. On Dreamcast, press Enter, Esc, or Space to skip a playing intro.

| Action | Key |
| ------ | --- |
| Move | Arrow keys |
| Jump | `X` |
| Whip | `Z` |
| Lash | `C` |
| Run | `V` |
| Pause | `Esc` (`F1` on WebAssembly) |
| Back / Confirm | `Esc` / `Enter` |

Gamepads share the same layout: D-pad or left stick to move, bottom face
button to jump or confirm, left face button to whip, right face button to
lash, and top face button or right shoulder/trigger to run. The left
shoulder/trigger uses alternate lash. Start pauses or backs out of menus;
Back also backs out where the controller has that button.

| Build | Controller support |
| --- | --- |
| Windows desktop (Win32) | XInput gamepads; legacy WinMM joystick bindings are still supported |
| Windows / Xbox (UWP) | XInput |
| Linux, macOS | SDL2-mapped gamepads |
| WebAssembly | SDL2-mapped gamepads exposed by the browser; press a controller button after focusing the game |
| Android | SDL2-mapped gamepads or the on-screen touch controls |
| Dreamcast | Maple controllers |

