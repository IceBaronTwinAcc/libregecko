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
    parser.add_argument("--sd-image", type=Path, required=True, help="FAT32 image with apps/gex/Gex retail files")
    parser.add_argument("--build-dir", type=Path, default=root / "build/wii")
    parser.add_argument("--work-dir", type=Path, default=root / "bin/Wii/Debug")
    parser.add_argument("--cpu", choices=("jit", "interpreter"), default="jit")
    parser.add_argument("--controller", choices=("gamecube", "nunchuk"), default="gamecube")
    parser.add_argument("--display-aspect", choices=("4:3", "16:9"), default="4:3")
    parser.add_argument("--scenario", choices=("gameplay", "demos"), default="gameplay")
    parser.add_argument("--demo-reference", type=Path, help="Native --demos log to compare gameplay and exit frames")
    parser.add_argument("--timeout", type=int, default=300)
    args = parser.parse_args()
    if args.demo_reference and (args.scenario != "demos" or not args.demo_reference.is_file()):
        parser.error("--demo-reference requires the demos scenario and an existing native log")
    build = args.build_dir.resolve()
    for path in (args.sd_image, build / "Gex.elf", build / "boot.dol"):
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
    (config / "WiimoteNew.ini").write_text(remote + "".join(f"[Wiimote{i}]\nSource = 0\n" for i in range(2, 5)))
    sd = state / "sd.raw"
    shutil.copyfile(args.sd_image, sd)
    socket = state / "debug.sock"
    if len(os.fsencode(socket)) >= 104:
        parser.error("Work directory is too long for a Unix debugger socket")
    (state / "tmp").mkdir()
    env = dict(os.environ, QT_QPA_PLATFORM="xcb", SDL_AUDIODRIVER="dummy", TMPDIR=str(state / "tmp"),
               XDG_RUNTIME_DIR=str(state), GEX_WII_SMOKE_DIR=str(state), GEX_WII_PYTHON=sys.executable,
               GEX_WII_CONTROLLER=args.controller)
    if args.demo_reference:
        env["GEX_WII_DEMO_REFERENCE"] = str(args.demo_reference.resolve())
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
            "Core.SIDevice0": 6 if args.controller == "gamecube" else 0,
            "Core.WiiSDCard": True,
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
                     "-ex", "target remote " + str(socket), "-x",
                     str(root / "tools" / ("wii_dolphin_demos.gdb" if args.scenario == "demos"
                                          else "wii_dolphin_smoke.gdb"))],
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
        if result or "WII SMOKE PASS" not in output:
            raise RuntimeError("Wii smoke failed; inspect gdb.log")
        return 0
    finally:
        for process in reversed(processes):
            stop(process)


if __name__ == "__main__":
    sys.exit(main())
