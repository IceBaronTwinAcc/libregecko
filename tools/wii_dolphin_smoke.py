#!/usr/bin/env python3
"""Exercise a Wii build through an isolated, muted Dolphin instance."""

import argparse
import os
from pathlib import Path
import select
import shutil
import signal
import subprocess
import sys
import tempfile
import time


def stop(process):
    if process.poll() is None:
        try:
            os.killpg(process.pid, signal.SIGTERM)
        except ProcessLookupError:
            return
        try:
            process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd-image", type=Path, help="FAT32 image with apps/gex/Gex retail files")
    parser.add_argument("--build-dir", type=Path, default=root / "build/wii")
    parser.add_argument("--work-dir", type=Path, default=root / "bin/Wii/Debug")
    parser.add_argument("--cpu", choices=("jit", "interpreter"), default="jit")
    parser.add_argument("--controller", choices=("gamecube", "nunchuk", "classic"), default="gamecube")
    parser.add_argument("--display-aspect", choices=("4:3", "16:9"), default="4:3")
    parser.add_argument("--video-standard", choices=("NTSC", "PAL", "MPAL"),
                        help="Override the cached console video standard for mode-selection testing")
    parser.add_argument("--scenario", choices=("gameplay", "demos", "av", "options", "fmv", "title", "shutdown", "camera", "endian", "missing-assets"),
                        default="gameplay")
    parser.add_argument("--dismiss-button", choices=("A", "Start"), default="A",
                        help="Button to dismiss the missing-assets screen")
    parser.add_argument("--accurate-cpu-cache", action="store_true", help="Emulate the PowerPC data cache")
    parser.add_argument("--avi-dir", type=Path, help="Copy original retail AVI files into the isolated test SD image")
    parser.add_argument("--fmv-movie", type=int, choices=(0, 1, 2), default=0)
    parser.add_argument("--fmv-reference-dir", type=Path, help="Native gex_fmv_test RGB frame dumps")
    parser.add_argument("--fmv-skip-after", type=int, default=0, help="Test controller skip after this many movie frames")
    parser.add_argument("--fmv-close-after", type=int, default=0, help="Test Home/exit after this many movie frames")
    parser.add_argument("--demo-reference", type=Path, help="Native --demos log to compare gameplay and exit frames")
    parser.add_argument("--timeout", type=int, default=300)
    args = parser.parse_args()
    if not args.sd_image and args.scenario != "missing-assets":
        parser.error("--sd-image is required outside the missing-assets scenario")
    if args.demo_reference and (args.scenario != "demos" or not args.demo_reference.is_file()):
        parser.error("--demo-reference requires the demos scenario and an existing native log")
    if args.scenario == "fmv" and (not args.avi_dir or not args.fmv_reference_dir):
        parser.error("--scenario fmv requires --avi-dir and --fmv-reference-dir")
    if args.fmv_skip_after and args.fmv_close_after:
        parser.error("--fmv-skip-after and --fmv-close-after are mutually exclusive")
    if any(value != 0 and value < 60 for value in (args.fmv_skip_after, args.fmv_close_after)):
        parser.error("FMV control tests require at least 60 frames to verify audio")
    build = args.build_dir.resolve()
    for path in ([args.sd_image] if args.sd_image else []) + [build / "Gex.elf", build / "boot.dol"]:
        if not path.is_file():
            parser.error(f"Missing input: {path}")
    for tool in ("Xvfb", "dolphin-emu", "gdb"):
        if not shutil.which(tool):
            parser.error(f"Missing development tool: {tool}")
    args.work_dir.mkdir(parents=True, exist_ok=True)
    state = Path(tempfile.mkdtemp(prefix="dolphin-smoke-", dir=args.work_dir.resolve()))
    print(f"Dolphin smoke artifacts: {state}", flush=True)
    profile = state / "user"
    config = profile / "Config"
    config.mkdir(parents=True)
    (profile / "Pipes").mkdir()
    fifo = profile / "Pipes/Gex"
    os.mkfifo(fifo)
    mappings = {
        **{f"Buttons/{b}": f"Button {b}" for b in ("A", "B", "X", "Y", "Z", "Start")},
        **{f"D-Pad/{b}": f"Button D_{b.upper()}" for b in ("Up", "Down", "Left", "Right")},
    }
    mappings["Buttons/Start"] = "Button START"
    (config / "GCPadNew.ini").write_text(
        "[GCPad1]\nDevice = Pipe/0/Gex\n"
        + "".join(f"{key} = `{value}`\n" for key, value in mappings.items())
    )
    remote = "[Wiimote1]\nSource = 0\n"
    if args.controller == "nunchuk":
        remote = (
            "[Wiimote1]\nSource = 1\nDevice = Pipe/0/Gex\nExtension = Nunchuk\n"
            "Buttons/A = `Button A`\nButtons/B = `Button B`\n"
            "Buttons/+ = `Button START`\nButtons/- = `Button Y`\nButtons/Home = `Button L`\n"
            "D-Pad/Up = `Button D_UP`\nD-Pad/Down = `Button D_DOWN`\n"
            "D-Pad/Left = `Button D_LEFT`\nD-Pad/Right = `Button D_RIGHT`\n"
            "Nunchuk/Buttons/C = `Button X`\nNunchuk/Buttons/Z = `Button Z`\n"
            "Nunchuk/Stick/Left = `Axis MAIN X -`\nNunchuk/Stick/Right = `Axis MAIN X +`\n"
            "Nunchuk/Stick/Up = `Axis MAIN Y +`\nNunchuk/Stick/Down = `Axis MAIN Y -`\n"
        )
    elif args.controller == "classic":
        remote = (
            "[Wiimote1]\nSource = 1\nDevice = Pipe/0/Gex\nExtension = Classic\n"
            "Classic/Buttons/B = `Button A`\nClassic/Buttons/A = `Button B`\n"
            "Classic/Buttons/Y = `Button X`\nClassic/Buttons/X = `Button Y`\n"
            "Classic/Buttons/+ = `Button START`\nClassic/Buttons/- = `Axis C X +`\n"
            "Classic/Buttons/Home = `Button L`\n"
            "Classic/Buttons/ZL = `Button Z`\nClassic/Buttons/ZR = `Button R`\n"
            "Classic/Triggers/L = `Axis L +`\nClassic/Triggers/R = `Axis R +`\n"
            "Classic/D-Pad/Up = `Button D_UP`\nClassic/D-Pad/Down = `Button D_DOWN`\n"
            "Classic/D-Pad/Left = `Button D_LEFT`\nClassic/D-Pad/Right = `Button D_RIGHT`\n"
            "Classic/Left Stick/Left = `Axis MAIN X -`\nClassic/Left Stick/Right = `Axis MAIN X +`\n"
            "Classic/Left Stick/Up = `Axis MAIN Y +`\nClassic/Left Stick/Down = `Axis MAIN Y -`\n"
        )
    (config / "WiimoteNew.ini").write_text(remote + "".join(f"[Wiimote{i}]\nSource = 0\n" for i in range(2, 5)))
    sd = state / "sd.raw"
    if args.sd_image:
        shutil.copyfile(args.sd_image, sd)
    if args.avi_dir:
        subprocess.run(["mmd", "-i", str(sd), "::/apps/gex/Gex/AVI"], check=True)
        for movie in range(3):
            subprocess.run(["mcopy", "-i", str(sd), str(args.avi_dir / f"GEX{movie:03}.AVI"),
                            "::/apps/gex/Gex/AVI/"], check=True)
    socket = state / "debug.sock"
    if len(os.fsencode(socket)) >= 104:
        parser.error("Work directory is too long for a Unix debugger socket")
    (state / "tmp").mkdir()
    env = dict(os.environ, QT_QPA_PLATFORM="xcb", SDL_AUDIODRIVER="dummy", TMPDIR=str(state / "tmp"),
               XDG_RUNTIME_DIR=str(state), GEX_WII_SMOKE_DIR=str(state), GEX_WII_PYTHON=sys.executable,
               GEX_WII_CONTROLLER=args.controller, GEX_WII_SMOKE_SCENARIO=args.scenario)
    env["GEX_WII_CAMERA_SCRIPT"] = str(root / "tools/wii_dolphin_camera.gdb")
    env["GEX_WII_SDL_AUDIO_HELPER"] = str(root / "tools/wii_sdl_audio.py")
    env["GEX_WII_ENDIAN_SCRIPT"] = str(root / "tools/wii_dolphin_endian.gdb")
    if args.scenario == "missing-assets":
        gamecube = "GEX_PLATFORM_BACKEND:STRING=GAMECUBE" in (build / "CMakeCache.txt").read_text()
        env.update(GEX_CONSOLE_SMOKE_DIR=str(state), GEX_CONSOLE_PLATFORM="gamecube" if gamecube else "wii",
                   GEX_CONSOLE_BUTTON=args.dismiss_button)
    if args.demo_reference:
        env["GEX_WII_DEMO_REFERENCE"] = str(args.demo_reference.resolve())
    if args.video_standard:
        env["GEX_WII_VIDEO_STANDARD"] = args.video_standard
    if args.scenario == "fmv":
        env["GEX_WII_FMV_MOVIE"] = str(args.fmv_movie)
        env["GEX_WII_FMV_REFERENCE_DIR"] = str(args.fmv_reference_dir.resolve())
        env["GEX_WII_FMV_SKIP_AFTER"] = str(args.fmv_skip_after)
        env["GEX_WII_FMV_CLOSE_AFTER"] = str(args.fmv_close_after)
        env["GEX_WII_FMV_FRAMES"] = subprocess.check_output(
            ["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=nb_frames",
             "-of", "csv=p=0", str(args.avi_dir / f"GEX{args.fmv_movie:03}.AVI")], text=True).strip()
    processes = []
    try:
        read, write = os.pipe()
        try:
            xvfb = subprocess.Popen(
                ["Xvfb", "-displayfd", str(write), "-screen", "0", "800x600x24", "-nolisten", "tcp"],
                pass_fds=(write,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True,
                env=env,
            )
            processes.append(xvfb)
        finally:
            os.close(write)
        with os.fdopen(read) as pipe:
            if not select.select([pipe], [], [], 15)[0]:
                raise RuntimeError("Xvfb startup timed out")
            display = pipe.readline().strip()
            if not display or xvfb.poll() is not None:
                raise RuntimeError("Xvfb failed to start")
            env["DISPLAY"] = ":" + display
        overrides = {
            "Core.CPUCore": 1 if args.cpu == "jit" else 0,
            "Core.CPUThread": False,
            "Core.AccurateCPUCache": args.accurate_cpu_cache,
            "Core.SIDevice0": 6 if args.controller == "gamecube" else 0,
            "Core.WiiSDCard": bool(args.sd_image),
            "Core.OverclockEnable": False,
            "Core.WiiSDCardEnableFolderSync": False,
            "General.WiiSDCardPath": sd,
            "General.GDBSocket": socket,
            "Analytics.Enabled": False,
            "Analytics.PermissionAsked": True,
            "Interface.ConfirmStop": False,
            "Interface.OnScreenDisplayMessages": False,
            "Input.BackgroundInput": True,
            "DSP.Backend": "No audio output",
            "DSP.Muted": True,
            "DSP.Volume": 0,
        }
        with (state / "dolphin.log").open("w") as log:
            dolphin = subprocess.Popen(
                ["dolphin-emu", "--batch", "--debugger", "--user=" + str(profile),
                 "--exec=" + str(build / "boot.dol"), "--video_backend=OGL",
                 f"--config=SYSCONF.IPL.AR={int(args.display_aspect == '16:9')}",
                 "--config=Graphics.Settings.SafeTextureCacheColorSamples=0",
                 "--config=Graphics.Hacks.XFBToTextureEnable=False",
                 "--config=Graphics.Hacks.DeferEFBCopies=False"]
                + [f"--config=Dolphin.{key}={value}" for key, value in overrides.items()],
                env=env, stdout=log, stderr=subprocess.STDOUT, start_new_session=True,
            )
            processes.append(dolphin)
            deadline = time.monotonic() + 30
            while not socket.exists():
                if dolphin.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError("Dolphin debugger failed to start; inspect dolphin.log")
                time.sleep(0.1)
            with (state / "gdb.log").open("w") as debug_log:
                debugger = subprocess.Popen(
                    ["gdb", "--nx", "--nh", "--batch", str(build / "Gex.elf"),
                     "-ex", "target remote " + str(socket),
                     *([] if args.scenario == "missing-assets" else
                       ["-x", str(root / "tools/wii_dolphin_video.gdb")]), "-x",
                     str(root / "tools" / {"gameplay": "wii_dolphin_smoke.gdb",
                                          "demos": "wii_dolphin_demos.gdb",
                                          "av": "wii_dolphin_av.gdb",
                                          "title": "wii_dolphin_title.gdb",
                                          "shutdown": "wii_dolphin_shutdown.gdb",
                                          "camera": "wii_dolphin_smoke.gdb",
                                          "endian": "wii_dolphin_smoke.gdb",
                                          "options": "wii_dolphin_options.gdb",
                                          "fmv": "wii_dolphin_fmv.gdb",
                                          "missing-assets": "console_missing_assets.gdb"}[args.scenario])],
                    env=env, stdout=debug_log, stderr=subprocess.STDOUT, start_new_session=True,
                )
                processes.append(debugger)
                try:
                    result = debugger.wait(timeout=args.timeout)
                except subprocess.TimeoutExpired:
                    os.killpg(debugger.pid, signal.SIGINT)
                    try:
                        debugger.wait(timeout=8)
                    except subprocess.TimeoutExpired:
                        pass
                    raise RuntimeError("Wii smoke timed out; inspect gdb.log")
        output = (state / "gdb.log").read_text()
        print("\n".join(output.splitlines()[-30:]))
        marker = "CONSOLE MISSING ASSETS PASS" if args.scenario == "missing-assets" else "WII SMOKE PASS"
        if result or marker not in output:
            raise RuntimeError("Wii smoke failed; inspect gdb.log")
        if args.scenario != "missing-assets" and "WII VIDEO: verified 240p VI output " not in output:
            raise RuntimeError("Wii video check failed; inspect gdb.log")
        if args.scenario == "camera" and "WII CAMERA PASS" not in output:
            raise RuntimeError("Wii camera activation failed; inspect gdb.log")
        if args.scenario == "endian" and "WII ENDIAN PASS" not in output:
            raise RuntimeError("Wii endian regression failed; inspect gdb.log")
        if args.scenario == "options" and args.controller == "nunchuk" and "WII INPUT PASS" not in output:
            raise RuntimeError("Wii independent direction bindings failed; inspect gdb.log")
        return 0
    finally:
        for process in reversed(processes):
            stop(process)


if __name__ == "__main__":
    sys.exit(main())
