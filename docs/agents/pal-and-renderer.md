# Guide: Platform Abstraction Layer (PAL) & Renderer Work

Read this when editing `include/gex/platform/` or shared files in `src/platform/`.

## PAL Header Map (`include/gex/platform/`)

| Header | Responsibility |
| --- | --- |
| `video.h` | `VideoWindow`, display modes, aspect ratio (4:3 / 16:9), RGB555/RGB888 presentation, vsync, fullscreen. |
| `renderer.h` | `RendererBackend` interface binding engine draw lists to either software rasterizer or custom GPU renderer (e.g., Dreamcast PVR). |
| `pixel_scaler.h` | Software upscalers (xBRZ 2x, Scale2x), display-fit helpers, and 2-pass `bilateral-2p` debanding filter. |
| `audio.h` | PCM output lifecycle, sound worker thread, music streaming hooks. |
| `input.h` | Logical game actions, keyboard/gamepad polling, text input, close request. |
| `fs.h` | Read-only asset I/O and the writable `StorageBackend` interface. Path and case handling live in the backend. |
| `timer.h` | Monotonic clock and frame-pacing sleep. |
| `memory.h` | Tracked heap allocation wrappers. |
| `asset_setup.h` | Required-file validation (`has_required_assets`, `missing_required_assets`), interactive folder picker (`AssetPickerHooks`), and asset copy with progress callback. |

## Key Design Invariants

### 1. Renderer Independence (`GEX_RENDERER_BACKEND`)
- `SOFTWARE`: builds `gex_renderer_software` (`src/engine/render/software/*.cpp`) and defines `GEX_RENDERER_SOFTWARE=1` for the platform target.
- `GEX_ENABLE_BGFX=ON` makes `BGFX` the default on supported desktop/UWP/Android/WebAssembly builds. Explicit `SOFTWARE` remains valid. Keep software linked for initialization fallback; never create an SDL window renderer while bgfx owns that window's graphics context. Destroy/unbind bgfx before destroying the SDL window.
- The Video tab's Renderer preference is a persisted native API ID, not a middleware name. Apply it only when creating the next window/application session. Fresh defaults try native backends and check required capabilities before falling back to Software; do not add startup rendering tests or performance thresholds. Keep each advertised API paired with its embedded shader profile.
- The Renderer value defaults to the active API, then displays only the pending API after a menu adjustment. Cycle from the displayed API, retain the pending selection when reopening the menu, and apply it on the next launch. Linux accepts SDL's X11 window/display or Wayland surface/display, with the matching native-handle type. Wayland OpenGL uses EGL; do not force XWayland or change the user's SDL driver.
- Preserve a supported native backbuffer format across reset/recovery; Vulkan surfaces can negotiate RGBA8 instead of the initial BGRA8 request. Android disables debug object naming to avoid Ranchu's Vulkan metadata corruption, not Debug assertions or pixel comparisons.
- bgfx consumes copied typed draws after deferred VRAM uploads, preserves sequential ordering and exact RGB555 blending, and runs filters on the GPU without steady-state readback. Bind valid, non-target textures for every sampler even when its shader branch is inactive: WebGL rejects stale framebuffer/sampler aliases. Keep context-restoration ownership and the existing SDL touch overlay intact.
- Coalesce VRAM uploads into a packed dirty rectangle; initialize/recover textures with a full upload. Track CPU recovery snapshots independently of GPU upload completion so pending updates survive frozen frames and failed submissions. Batch only consecutive opaque rectangles, sprites and continuous-UV quads, carrying each draw's material, atlas bounds and midpoint offset; never sort or merge blend-dependent draws or legacy scanline quads. Keep retained CPU draws compact and expand material attributes only for GPU geometry; screen/filter/overlay passes retain their smaller vertex layout. Retain pause/backdrop composition when bypassing an otherwise redundant resolve pass.
- Mark direct hardware quads with `continuous_uv`: their exclusive texel-edge endpoints require pixel-center sampling and atlas-bound clamping. bgfx must not apply packed-packet flip corrections or the legacy scanline rasterizer to these draws. Untagged packed quads retain software-compatible sampling; PVR keeps its existing continuous UVs.
- Loading cards use ARGB1555 (red in bits 10-14, blue in bits 0-4), unlike the PS1 BGR555 framebuffer consumed by `frame_rgb`. Preserve that format at the PAL boundary and decode it explicitly in bgfx.
- bgfx samples performance on actual presentations and draws the existing overlay glyphs as GPU geometry after image filtering, including frozen frames and recovery. Debanding, Scale2x/xBRZ, and nearest/bilinear/sharp-bilinear display scaling stay in bgfx passes; CPU filters belong only to software fallback. Full-presentation readback is explicit test-only work, not part of frame rendering.
- Retain performance-overlay vertex buffers independently per text line; text or fit changes rebuild only affected geometry, while color-only changes remain uniforms. Destroy the GPU buffers during shutdown and invalidate their geometry after recovery.
- Destination-dependent draws may reuse a blend snapshot only when their clipped, positioned bounds do not overlap any scene write since that snapshot. Include intervening opaque batch members and the legacy quad's maximum edge; bounded tracking must conservatively invalidate on overflow. Preserve submission order and exact RGB555 blending.
- Retain the touch overlay's CPU raster and a bounded cache of control-state images. Ordinary input changes update only affected regions; include overlapping controls whole to preserve SDL sampling and blend order. Cache isolated D-pad discs and their pressed/released frames before drawing arrows, capturing layers during normal rendering rather than warming up directions. Retain at most these three backgrounds per isolated D-pad, not an image per direction, within the shared cache budget; prefer evicting complete state images. Overlapping controls retain the original composed path. Cache keys track rendered state, not unused D-pad stick coordinates. Layout, editor, opacity, safe-area and output-size changes require a full redraw. GPU subregion uploads require an exact previous-revision match; missed CPU updates, legacy painters, resizing and GPU recovery require a full upload. Keep drawing the retained GPU texture on every visible presentation.
- Gameplay touch events update input/overlay state for the next scheduled presentation, not an extra repaint from the event pump. Keep immediate editor and frozen-frame feedback, where scheduled gameplay presentations may be stopped.
- Direct submission does not imply fixed game pacing. bgfx uses the same 30 Hz simulation deadlines and timed 60 Hz midpoint presentations as software, regardless of VSync or monitor refresh rate. Only explicitly fixed-paced backends such as Dreamcast PVR report `paces_game_ticks()`.
- A backend may accept `set_half_step_deadline()` and `set_full_step_deadline()` to prepare draws, uploads and overlay work before blocking at its final presentation boundary. `UpdateTimer` delegates its full-step wait only after a successful direct midpoint; loading, frozen frames and backends that decline retain the engine-side wait. A failed scheduled full step must still finish its wait so GPU failures cannot accelerate simulation. Consume deadlines once and clear them for unrelated presentations and recovery.
- Android bgfx prepares the complete backbuffer using `BGFX_FRAME_FLUSH` before a scheduled wait, then presents with `BGFX_RESET_FLIP_AFTER_RENDER` and an empty final frame. A flush must not swap; each successful presentation must swap once. Do not apply this split to browser canvases, which may publish or discard their backbuffer when a blocking wait yields to the browser.
- `UpdateTimer` owns the shared 33/33/34 ms tick phase; midpoint and pause presentations read its next half-tick deadline. Midpoint suppression must not change simulation cadence, and pause menus must retain software deadlines unless the backend explicitly paces game ticks.
- UWP and Android shut down bgfx synchronously in the main-thread `SDL_APP_WILLENTERBACKGROUND` event watch. Reacquire SDL's native window handle and rebuild owned frame/VRAM/pause state when foreground events are polled; never use the worker-thread background event for graphics operations. SDL owns the native window, bgfx owns its graphics context.
- `CUSTOM`: omits `gex_renderer_software` and defines `GEX_NO_SOFTWARE_FRAMEBUFFER=1`. The platform must bind a `gex::RendererBackend` before the first frame (see `src/platform/dreamcast/pvr_renderer.cpp`).
- Any PAL change to `video.h` or `renderer.h` must compile under BOTH `SOFTWARE` and `CUSTOM`.
- Dreamcast has no CPU VRAM shadow. `NativeTextureMemory` owns resident PAL4 pages in video RAM; cached 8-bit/ARGB1555 views and overflow atlases can be rebuilt from them. Cache resets must retain those pages because upload sources may already be freed. Synchronize native writes with GPU readers, invalidate overlapping derived views, and keep palette caches coherent with uploads. Use store queues for complete Morton blocks and aligned 32-bit read/modify/write pairs for partial uploads; never use byte/halfword bus writes. Reconstruct views only for draws that sample them; atlas baking reads bounded Morton-aligned row bands through the shared scratch buffer.
- Native write hazards retain the union of submitted source blocks until both TA and ISP are idle. Do not clear that union at scene boundaries or on TA readiness alone. Derived views start entirely dirty and reconstruct only the union of blocks sampled by the current draw lists; unsampled blocks must remain dirty across updates and ping-pong buffers.

### 2. Pixel Scaler & Debanding Pipeline (`src/platform/pixel_scaler.cpp`)
- Debanding (`bilateral-2p`) runs **before** 2× pixel-art upscaling on the native-resolution RGB framebuffer, never after upscaling. Scale2x tests color equality on the original pixels and takes output colors from the debanded pixels.
- Debanding and xBRZ can split a frame's rows between the caller and one persistent worker when multiple CPUs are available; native Wii U uses `OSGetCoreCount` and up to two helpers. All stripes finish before the caller can upload the frame. On threaded WebAssembly, keep SDL on the browser thread and yield via Asyncify while waiting for the filter worker. Single-core devices, small frames, Dreamcast, and the WebAssembly fallback use the serial path; Scale2x stays serial.
- When changing image options, trace `src/game/ui/options_menu.cpp` through `src/game/core/settings.cpp` to the affected `VideoWindow` implementations. Do not assume a filter is used by every backend or by FMV presentation.
- Any new filter or shader algorithm must be license-compatible with `GPL-2.0-or-later`; report its attribution details to the user (see [licensing-and-branding.md](licensing-and-branding.md)).

### 3. Interactive Asset Setup (`asset_setup.h` / `asset_setup.cpp`)
- Required files: `GEX.exe`, `SFX/GEX.SFX`, `IDL/GEX000.IDL`, `LEV/`. See [retail file layout](../building.md#required-retail-game-files) for optional media and the reference executable fingerprint.
- The shared desktop setup expects these hooks, supplied by the desktop picker or the stub:
  - `platform_show_asset_prompt()`
  - `platform_show_asset_error()`
  - `platform_pick_asset_folder()`
  - `platform_pick_asset_folder_ex()` returning `AssetPickStatus` (`Selected`, `Cancelled`, or `Unavailable`).
- Keep `AssetPickerHooks` backward-compatible with unit tests (`tests/asset_setup.cpp`): when `hooks != nullptr`, do not fall back to real GUI dialogs if `hooks->show_error` is `nullptr`.
- Android, WebAssembly, and UWP have separate setup flows; see the [platform entry points](platforms.md#existing-platform-matrix).
- Follow [AGENTS.md](../../AGENTS.md#non-negotiable-rules) for user-visible dialog and error text.

### 4. FMV Playback (`src/platform/ffmpeg_video.cpp`)
- The shared video connector uses a bound movie player first (Dreamcast), then FFmpeg when `GEX_HAVE_FFMPEG=1` and a display is bound. With no player available, FMV requests must fail cleanly without stalling startup or menus.

### 5. Save & Settings Files (`src/platform/stdio/save_file.cpp`)
- Non-Dreamcast builds share `stdio/save_file.cpp` with platform-specific paths. For desktop fixture runs, isolate both `GEX_SAVE_PATH` and `GEX_SETTINGS_PATH`.
- Dreamcast uses `src/platform/dreamcast/save_vmu.cpp` (VMU).

### 6. Gamepad Input
- `src/platform/gamepad.cpp` owns the shared physical-button mapping, stick deadzone, menu edges, and Start pause behavior. Native adapters translate SDL2 GameController, XInput, or Dreamcast Maple state; keep legacy joystick bindings and Android touch controls separate.
- Run the `sdl-gamepad` CTest case for automated hot-plug and input coverage. Check actual hardware or the browser for native discovery and button mapping.

### 7. Dreamcast Audio
- `src/platform/dreamcast/audio.cpp` implements the buffer API directly with AICA voices. The Dreamcast target does not link `src/platform/pcm.cpp` or run its SH-4 PCM mixer. Music updates the hardware loop in place; long voice clips refill a two-half AICA buffer.
- The movie player uses a separate KallistiOS PCM stream; both paths serialize their SPU RAM uploads through `spu_transfer.cpp`. Keep volume and pan on the hardware channels, and use the AICA playhead for music half-buffer refills.
- For timing comparisons, measure SH-4 mixing separately from sample uploads and disc I/O. Flycast guest timings are useful for comparing builds; confirm real-hardware timing and listening quality separately.
- Music input-ring refills are worker-owned and run outside the shared stream mutex. Voice loading likewise keeps an unpublished buffer alive across disc I/O before publishing it under the mutex. Publish the paused acknowledgement only after pending I/O finishes, so shutdown cannot release an in-flight file or device.
- `GEX_DC_FRAME_DIAGNOSTICS` buffers missed-frame timings and VBlank CPU samples until music is paused. `GEX_DC_RENDER_STATS` enables periodic serial renderer statistics. Both default off: synchronous serial output can itself miss refreshes and must not run during cadence measurements.

## Verification Checklist

1. Start with the affected backend. For shared PAL changes, build and test both `linux-native` (`SDL2`) and `linux-null` (`NULL`).
2. For a signature change, search for all implementations and callers, including the `stdio/` adapters, platform stubs, and test doubles. Use `CMakeLists.txt` to see which ones each target links.
3. For changes to `asset_setup.*` or a picker, start with the [focused `asset-setup` test](debugging-and-testing.md#1-standard-ctest-suites-fast-no-retail-assets-needed). It covers shared setup logic, not the actual OS dialog; verify the dialog separately on the affected platform.
