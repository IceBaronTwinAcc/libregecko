#!/usr/bin/env python3
"""Exercise the native Wii U RPX in an isolated, muted Cemu profile."""

import argparse
import os
from pathlib import Path
import select
import shutil
import signal
import socket
import subprocess
import tempfile
import time

from wii_dolphin_smoke import stop


def keys(*pressed):
    if not getattr(keys, "focused", False):
        windows = subprocess.check_output(
            ["xdotool", "search", "--onlyvisible", "--pid", os.environ["GEX_WIIU_CEMU_PID"]], text=True).splitlines()
        if not windows:
            raise RuntimeError("No Cemu window exists in the isolated Xvfb display")
        subprocess.run(["xdotool", "windowfocus", windows[0], "mousemove", "--window", windows[0],
                        "400", "300", "click", "1"], check=True)
        keys.focused = True
    command = ["xdotool"]
    for name in ("a", "b", "x", "y", "p", "Left", "Right", "Up", "Down"):
        command.extend(["keydown" if name in pressed else "keyup", name])
    subprocess.run(command, check=True)
    time.sleep(0.02)


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd-image", type=Path)
    parser.add_argument("--scenario", choices=("gameplay", "missing-assets"), default="gameplay")
    parser.add_argument("--dismiss-button", choices=("A", "Start"), default="A")
    parser.add_argument("--timeout", type=int, default=180)
    args = parser.parse_args()
    if not args.sd_image and args.scenario != "missing-assets":
        parser.error("--sd-image is required outside the missing-assets scenario")
    for path in ([args.sd_image] if args.sd_image else []) + [root / "build/wiiu/Gex.elf", root / "build/wiiu/Gex.rpx"]:
        if not path.is_file():
            parser.error(f"Missing input: {path}")
    for tool in ("cemu", "Xvfb", "gdb", "mcopy", "xdotool"):
        if not shutil.which(tool):
            parser.error(f"Missing development tool: {tool}")
    work = root / "bin/WiiU/Debug"
    work.mkdir(parents=True, exist_ok=True)
    state = Path(tempfile.mkdtemp(prefix="cemu-smoke-", dir=work))
    print(f"Cemu smoke artifacts: {state}", flush=True)
    config = state / "config/Cemu"
    sd = state / "data/Cemu/sdcard/wiiu/apps/gex"
    config.mkdir(parents=True)
    sd.mkdir(parents=True)
    if args.sd_image:
        subprocess.run(["mcopy", "-s", "-i", str(args.sd_image.resolve()), "::/apps/gex/Gex", str(sd)], check=True)
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        port = reservation.getsockname()[1]
    (config / "settings.xml").write_text(
        f"<content><Debug><GDBPort>{port}</GDBPort></Debug>"
        "<Audio><TVVolume>0</TVVolume><PadVolume>0</PadVolume><InputVolume>0</InputVolume>"
        "<PortalVolume>0</PortalVolume></Audio></content>"
    )
    profiles = config / "controllerProfiles"
    profiles.mkdir()
    mapping = {1: 97, 2: 98, 3: 120, 4: 121, 9: 112, 11: 65362, 12: 65364, 13: 65361, 14: 65363}
    (profiles / "controller0.xml").write_text(
        "<emulated_controller><type>Wii U GamePad</type>"
        "<controller><api>Keyboard</api><uuid>keyboard</uuid><mappings>"
        + "".join(f"<entry><mapping>{button}</mapping><button>{key}</button></entry>"
                  for button, key in mapping.items())
        + "</mappings></controller></emulated_controller>"
    )
    (state / "tmp").mkdir()
    env = dict(os.environ, XDG_DATA_HOME=str(state / "data"), XDG_CONFIG_HOME=str(state / "config"),
               XDG_CACHE_HOME=str(state / "cache"), TMPDIR=str(state / "tmp"),
               SDL_AUDIODRIVER="dummy", SDL_VIDEODRIVER="x11", GDK_BACKEND="x11",
               PULSE_SERVER="/dev/null", PIPEWIRE_REMOTE="nonexistent",
               GEX_WIIU_SMOKE_DIR=str(state), GEX_WIIU_GDB_PORT=str(port))
    env.pop("WAYLAND_DISPLAY", None)
    env.pop("WAYLAND_SOCKET", None)
    if args.scenario == "missing-assets":
        env.update(GEX_CONSOLE_SMOKE_DIR=str(state), GEX_CONSOLE_PLATFORM="wiiu",
                   GEX_CONSOLE_BUTTON=args.dismiss_button)

    def terminate(signum, _frame):
        raise SystemExit(128 + signum)

    signal.signal(signal.SIGTERM, terminate)
    processes = []
    try:
        read, write = os.pipe()
        try:
            xvfb = subprocess.Popen(
                ["Xvfb", "-displayfd", str(write), "-screen", "0", "1280x720x24", "-nolisten", "tcp"],
                pass_fds=(write,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                start_new_session=True, env=env,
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
            print(f"Headless X11 display: {env['DISPLAY']} (Wayland disabled)", flush=True)
        with (state / "cemu.log").open("w") as log:
            cemu = subprocess.Popen(
                ["cemu", "-g", str(root / "build/wiiu/Gex.rpx"), "-m", str(state / "mlc"),
                 "--enable-gdbstub", "--force-interpreter"], cwd=state, env=env, stdout=log, stderr=subprocess.STDOUT,
                start_new_session=True,
            )
            processes.append(cemu)
            env["GEX_WIIU_CEMU_PID"] = str(cemu.pid)
            deadline = time.monotonic() + 40
            while True:
                if cemu.poll() is not None or time.monotonic() > deadline:
                    raise RuntimeError("Cemu debugger failed to start; inspect cemu.log")
                listeners = {f"socket:[{fields[9]}]" for line in Path("/proc/net/tcp").read_text().splitlines()[1:]
                             if (fields := line.split())[1].endswith(f":{port:04X}") and fields[3] == "0A"}
                owned = set()
                for fd in Path(f"/proc/{cemu.pid}/fd").iterdir():
                    try:
                        owned.add(os.readlink(fd))
                    except FileNotFoundError:
                        pass
                startup_log = state / "data/Cemu/log.txt"
                if listeners & owned and startup_log.exists() and "------- Run title -------" in startup_log.read_text():
                    break
                time.sleep(0.1)
            with (state / "gdb.log").open("w") as debug_log:
                debugger = subprocess.Popen(
                    ["gdb", "--nx", "--nh", "--batch", str(root / "build/wiiu/Gex.elf"),
                     "-ex", f"target remote 127.0.0.1:{port}",
                     "-x", str(root / "tools" / ("console_missing_assets.gdb" if args.scenario == "missing-assets"
                                                else "wiiu_cemu_smoke.gdb"))],
                    env=env, stdout=debug_log, stderr=subprocess.STDOUT, start_new_session=True,
                )
                processes.append(debugger)
                result = debugger.wait(timeout=args.timeout)
        output = (state / "gdb.log").read_text()
        print("\n".join(output.splitlines()[-35:]))
        marker = "CONSOLE MISSING ASSETS PASS" if args.scenario == "missing-assets" else "WII U SMOKE PASS"
        if result or marker not in output:
            raise RuntimeError("Wii U smoke failed; inspect gdb.log")
        return 0
    finally:
        for process in reversed(processes):
            stop(process)


if __name__ == "__main__":
    raise SystemExit(main())
