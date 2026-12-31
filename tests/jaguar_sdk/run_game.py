#!/usr/bin/env python3
"""Observe original first-level gameplay in isolated, stock-clock BigPEmu."""

import argparse
from contextlib import ExitStack
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import time

from run_emulator import compile_probe, emulator_process
from headless_x11 import PrivateDisplay


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("--timeout", type=int, default=120)
    parser.add_argument("--frames", type=int, default=30)
    parser.add_argument("--exercise-input", action="store_true")
    parser.add_argument("--stress-input", action="store_true")
    parser.add_argument("--compare-reference", action="store_true")
    parser.add_argument("--capture-textures", action="store_true")
    parser.add_argument("--capture-raw-pages", action="store_true")
    parser.add_argument("--expect-restarts", type=int, default=0)
    parser.add_argument("--profile-atlas", action="store_true")
    parser.add_argument("--profile-stages", action="store_true")
    args = parser.parse_args()
    if args.exercise_input and args.frames < 55:
        parser.error("--exercise-input requires at least 55 frames to verify the landing and release")
    if args.stress_input and (args.exercise_input or args.frames < 120):
        parser.error("--stress-input requires at least 120 frames and cannot be combined with --exercise-input")
    if args.expect_restarts < 0:
        parser.error("--expect-restarts cannot be negative")
    root = Path(__file__).resolve().parents[2]
    build = args.build.resolve()
    sdk = Path(os.environ.get("GEX_JAGUAR_SDK", root / "bin/Jaguar/SDK"))
    emulator = Path(os.environ.get("GEX_BIGPEMU", root / "bin/Jaguar/BigPEmu/bigpemu/bigpemu")).resolve()
    symbols = {}
    for line in subprocess.check_output(
        [sdk / "bin/m68k-jaguar-elf-nm", "-P", build / "Gex.elf"], text=True
    ).splitlines():
        fields = line.split()
        if len(fields) >= 3:
            symbols[fields[0]] = int(fields[2], 16)
    config = build / "game-emulator.bigpcfg"
    config.write_text(json.dumps({"BigPEmuConfig": {
        "System": {"RISCClock": 2, "M68KClock": 2, "BlitterSpeed": 2, "PipelineEnabled": 1, "RunAhead": 0},
        "Video": {"DisplayMode": 1},
    }}))
    header = "".join(
        f"#define {macro} 0x{symbols[symbol]:x}\n"
        for macro, symbol in (
            ("PHASE", "jaguar_phase"), ("FRAMES", "jaguar_frames"), ("HEAP", "jaguar_heap_peak"),
            ("RESTARTS", "jaguar_restarts"),
            ("FAILURE", "jaguar_failure"), ("LOG", "jaguar_log"), ("LOG_POSITION", "jaguar_log_position"),
            ("EXCEPTION_SP", "jaguar_exception_sp"),
            ("RENDERER_SLOT", "_ZZN3gex6detail13renderer_slotEvE8renderer"),
            ("PAGES", "gpu_pages"),
            ("OBJECTS", "jaguar_visible_objects"), ("FIRST", "jaguar_visible_first"),
            ("PALETTE", "jaguar_visible_palette"), ("OBJECT_COUNT", "jaguar_visible_count"),
            ("DISPLAY_TOP", "jaguar_display_top"), ("NATIVE_DRAWS", "jaguar_native_draws"),
            ("VISIBLE", "jaguar_visible_pixels"),
            ("REJECTIONS", "jaguar_native_rejections"),
            ("FRAME_MS", "jaguar_frame_ms"), ("PREPARE_MS", "jaguar_prepare_ms"),
            ("GPU_MS", "jaguar_gpu_ms"), ("PRESENT_MS", "jaguar_present_ms"),
            ("UPLOAD_MS", "jaguar_upload_ms"),
            ("DSP_JOBS", "dsp_jobs"), ("VIDEO_SERIAL", "_ZN12_GLOBAL__N_1L12frame_serialE"),
            ("ATLAS_HITS", "jaguar_atlas_hits"), ("ATLAS_MISSES", "jaguar_atlas_misses"),
            ("ATLAS_SAMPLE",
             "_ZN3gex6jaguar11NativeAtlas6sampleERK10JaguarDrawPK17JaguarTexturePageRNS0_12NativeBitmapE"),
            ("NATIVE_MS", "jaguar_native_ms"), ("PATCH_MS", "jaguar_patch_ms"),
            ("CACHED_DRAWS", "jaguar_cached_draws"),
            ("RASTER_BATCHES", "jaguar_raster_batches"),
            ("PLAYER_X", "jaguar_player_x"), ("PLAYER_Y", "jaguar_player_y"),
            ("CAMERA_X", "jaguar_camera_x"), ("CAMERA_Y", "jaguar_camera_y"),
            ("INPUT", "jaguar_input"),
            ("LEVEL_INDEX", "gCurrentLevelIndex"), ("LEVEL_FLOW", "gGameLevelFlowState"),
            ("LEVEL_TRANSITION", "gLevelTransitionRequested"), ("PLAYER_HP", "gPlayerHitPointCount"),
            ("FREE_BLOCKS", "nblocksFree"), ("DRAW_COUNT", "gpu_draw_count"),
            ("DRAWS", "gpu_draws"),
            ("CLOCK", "_ZN12_GLOBAL__N_1L12millisecondsE"),
            ("MEMCPY", "memcpy"), ("MEMSET", "memset"),
            ("INIT_PACKETS", "graphics_reset_draw_packet_pool"), ("INIT_DRAW", "DRAW_Init"),
            ("INIT_SURFACES", "gfx_initialize_render_surfaces"), ("INIT_SETTINGS", "gex_settings_init"),
            ("INIT_PADS", "GXINP_InitPads"), ("INIT_SOUND", "SND_Init"),
            ("OPEN_GRAPHICS", "gfx_open_graphics"), ("INIT_BACKDROP", "gfx_initialize_backdrop"),
            ("OPEN_IDL", "idl_open_archive_file"),
        )
    )
    if args.compare_reference:
        header += "#define COMPARE_REFERENCE 1\n"
    if args.capture_textures:
        header += "#define CAPTURE_TEXTURES 1\n"
    if args.capture_raw_pages:
        header += "#define CAPTURE_RAW_PAGES 1\n"
    if args.profile_atlas:
        header += "#define PROFILE_ATLAS 1\n"
    if args.profile_stages:
        stage_symbols = (
            "M1_PlayLevel", "GOB_DoIt", "GOB_DrawList", "CLD_ProcessCollisions", "CAMERA_UpdateFollow",
            "M1_ProcessBlockAnims", "M1_ProcessTileAnims", "RM_DrawTiles", "CEL_DrawCels", "UpdateTimer",
            "_ZN12_GLOBAL__N_18Renderer7presentEv", "memcpy", "memset", "snprintf", "__divsi3_internal",
            "__udivsi3_internal", "__divdi3",
            "GOB_DisplayObject", "graphics_operation_primary", "image_operation", "image_clean_one",
            "select_tile_clean_one", "_ZN3gex9find_globEPKv", "graphics_resolve_sprite_modulation_color",
            "GOB_DisplayObjectScaleAndRotate", "GOB_DisplayObjectAtPos",
            "_ZN12_GLOBAL__N_18Renderer11upload_vramE6Rect16PKv17VramPixelEncoding",
            "_ZN3gex6jaguar13TextureMemory6uploadE6Rect16PKv17VramPixelEncodingRKNS0_12RomReadCacheE",
            "_ZN3gex6jaguar11NativeAtlas10invalidateE6Rect16",
            "_ZN3gex12_GLOBAL__N_1L16mapped_cache_tagEPKh",
            "_ZN12_GLOBAL__N_1L13append_nativeERN3gex6jaguar11ObjectFrameERK10JaguarDrawRjRb",
            "_ZN3gex6jaguar11NativeAtlas6sampleERK10JaguarDrawPK17JaguarTexturePageRNS0_12NativeBitmapE",
            "_ZNK3gex6jaguar11NativeAtlas6lookupEPKtm",
            "_ZNK3gex6jaguar11NativeAtlas12resolve_pageERK17JaguarTexturePage",
            "_ZN3gex6jaguar20prune_objects_on_dspERNS0_11ObjectFrameEPKmPt",
            "_ZN3gex6jaguar21finish_objects_on_dspERNS0_11ObjectFrameE",
            "_ZN3gex6jaguar15present_objectsERNS0_11ObjectFrameEPKt",
        )
        header += "#define PROFILE_STAGES 1\n#define STAGE_ADDRESSES {" + ",".join(
            hex(symbols[symbol]) for symbol in stage_symbols
        ) + "}\n"
    module = compile_probe(
        root, build, root / "bin/Jaguar/BigPEmu/Windows/BigPEmu.exe", config, header,
        Path(__file__).with_name("game_probe.c"), "libregecko_game_probe"
    )
    image = build / "Gex-private.rom"
    shutil.copyfile(module, image.with_suffix(".bigpcvm"))
    guest_log = emulator.parent / "debug_log.txt"
    guest_log.unlink(missing_ok=True)
    snapshot = emulator.parent / "Scripts/libregecko-frame.ppm"
    snapshot.unlink(missing_ok=True)
    if args.capture_textures:
        for path in (emulator.parent / "Scripts").glob("libregecko-textures-????.bin"):
            path.unlink()
    if args.capture_raw_pages:
        (emulator.parent / "Scripts/libregecko-rawpages-0000.bin").unlink(missing_ok=True)
    arguments = ["-forceloadaddr", "0x800000", "-forcerunaddr", hex(symbols["_start"]), "-logging"]
    with ExitStack() as stack:
        def preserve_captures():
            for enabled, pattern, directory in (
                (args.capture_textures, "libregecko-textures-????.bin", "texture-dumps"),
                (args.capture_raw_pages, "libregecko-rawpages-0000.bin", "raw-page-dumps"),
            ):
                if enabled:
                    destination = build / directory
                    destination.mkdir(exist_ok=True)
                    for path in (emulator.parent / "Scripts").glob(pattern):
                        shutil.copyfile(path, destination / path.name)
        stack.callback(preserve_captures)
        process = stack.enter_context(
            emulator_process(root, emulator, image, config, arguments, build / "game-emulator.log")
        )
        display = None
        input_step = 0
        stress_jump = False
        deadline = time.monotonic() + args.timeout
        last_report = ""
        while process.poll() is None and time.monotonic() < deadline:
            contents = guest_log.read_text(errors="replace") if guest_log.exists() else ""
            reports = list(re.finditer(
                r"LibreGecko game: phase=(\d+) frames=(\d+) heap=([0-9a-f]+) failure=([0-9a-f]+) "
                r"PC=([0-9a-f]+) SP=([0-9a-f]+) GPU=([0-9a-f]+)", contents
            ))
            if reports:
                report = reports[-1]
                if report[0] != last_report:
                    print(report[0], flush=True)
                    last_report = report[0]
                if int(report[4], 16) or not int(report[5], 16):
                    time.sleep(1)
                    raise RuntimeError(f"Guest failure; see {guest_log}")
                if int(report[1]) == 7:
                    raise RuntimeError(f"Guest left gameplay before the requested frame count; see {guest_log}")
                comparisons = re.findall(r"Reference: mismatches=(\d+)", contents)
                if args.compare_reference and any(int(value) for value in comparisons):
                    raise RuntimeError(f"Object Processor pixels differ from the full raster reference; see {guest_log}")
                if int(report[1]) == 6 and display is None:
                    display = PrivateDisplay(process, emulator, root / "bin/Jaguar/BigPEmu")
                    stack.callback(display.close)
                    stack.callback(display.capture, build / "jaguar-scanout.ppm")
                frame = int(report[2])
                if args.exercise_input and display:
                    if input_step == 0 and frame >= 1:
                        display.key(0xFF53, True)
                        input_step = 1
                    elif input_step == 1 and frame >= 20:
                        display.key(ord("d"), True)
                        input_step = 2
                    elif input_step == 2 and frame >= 24:
                        display.key(ord("d"), False)
                        input_step = 3
                    elif input_step == 3 and frame >= 45:
                        display.key(0xFF53, False)
                        input_step = 4
                if args.stress_input and display and frame >= 1:
                    if input_step == 0:
                        display.key(0xFF53, True)
                        input_step = 1
                    jump = frame >= 10 and (frame - 10) % 40 < 4
                    if jump != stress_jump:
                        display.key(ord("d"), jump)
                        stress_jump = jump
                if int(report[1]) == 6 and int(report[2]) >= args.frames:
                    if not snapshot.is_file():
                        raise RuntimeError(f"No completed framebuffer capture; see {guest_log}")
                    if args.compare_reference and not comparisons:
                        raise RuntimeError("The reference comparison did not execute")
                    shutil.copyfile(snapshot, build / "jaguar-frame.ppm")
                    states = [
                        tuple(map(int, match))
                        for match in re.findall(
                            r"Frame: game=(\d+) video=(\d+) hash=[0-9a-f]+ player=(-?\d+),(-?\d+) "
                            r"camera=(-?\d+),(-?\d+)", contents
                        )
                    ]
                    if args.exercise_input:
                        if input_step != 4 or len(states) < 30:
                            raise RuntimeError("The controller exercise did not finish")
                        start, end = states[0], states[-1]
                        if end[2] - start[2] < 64 * 65536 or end[4] - start[4] < 64 * 65536:
                            raise RuntimeError("Controller input did not move the player and camera")
                        if start[3] - min(state[3] for state in states) < 16 * 65536:
                            raise RuntimeError("The Jaguar A button did not produce a jump")
                        if abs(end[3] - start[3]) > 2 * 65536:
                            raise RuntimeError("The player did not land back on the starting floor")
                        print("Controller movement, A-button jump, landing and camera tracking passed.", flush=True)
                    if args.stress_input:
                        if input_step != 1 or len(states) < args.frames - 1:
                            raise RuntimeError("The controller stress route did not capture the requested frames")
                        xs = [state[2] // 65536 for state in states]
                        ys = [state[3] // 65536 for state in states]
                        print(f"Controller stress route: player x={min(xs)}..{max(xs)}, "
                              f"y={min(ys)}..{max(ys)} pixels.", flush=True)
                    if args.expect_restarts:
                        lifecycles = [
                            tuple(map(int, values))
                            for values in re.findall(
                                r"Lifecycle: level=(-?\d+) flow=-?\d+ transition=-?\d+ hp=(-?\d+) restarts=(\d+)",
                                contents
                            )
                        ]
                        first_states = {}
                        for level, hp, restarts in lifecycles:
                            first_states.setdefault(restarts, (level, hp))
                        initial_hp = first_states.get(0, (0, 0))[1]
                        if initial_hp <= 0 or any(
                            first_states.get(count) != (0, initial_hp)
                            for count in range(1, args.expect_restarts + 1)
                        ):
                            raise RuntimeError("The requested restarts did not restore first-level gameplay and full HP")
                        print(f"Verified {args.expect_restarts} restart(s) into first-level gameplay with full initial HP.",
                              flush=True)
                    if len(states) > 1:
                        elapsed = states[-1][1] - states[0][1]
                        if elapsed:
                            print(f"Observed cadence: {(states[-1][0] - states[0][0]) * 60 / elapsed:.2f} "
                                  "game ticks/s (NTSC emulated video frames).", flush=True)
                    print("Original first-level gameplay is advancing.", flush=True)
                    return
            time.sleep(0.25)
        raise RuntimeError(f"Game did not advance {args.frames} frames; see {guest_log}")


if __name__ == "__main__":
    main()
