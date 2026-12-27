#!/usr/bin/env python3
"""Run the retail-data-free bgfx fixture on an explicitly selected Android device."""

import argparse
import queue
import subprocess
import threading
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("apk")
    parser.add_argument("--serial", required=True)
    parser.add_argument("--api", type=int, choices=(2, 4))
    args = parser.parse_args()
    adb = ["adb", "-s", args.serial]
    activity = "com.gex.port/.BgfxTestActivity"
    launch = ["shell", "am", "start", "-n", activity]
    if args.api is not None:
        launch.extend(["--es", "renderer-api", str(args.api)])

    def run(*command):
        subprocess.run([*adb, *command], check=True, timeout=60)

    run("install", "-r", args.apk)
    run("shell", "am", "force-stop", "com.gex.port")
    timestamp = subprocess.check_output(
        [*adb, "shell", "date '+%m-%d %H:%M:%S.000'"], text=True, timeout=10
    ).strip()
    events = queue.Queue()
    log = subprocess.Popen(
        [*adb, "logcat", "-T", timestamp, "-v", "brief", "SDL:V", "SDL/APP:V", "*:S"],
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )

    def read_log():
        for line in log.stdout:
            events.put(line.rstrip())

    reader = threading.Thread(target=read_log, daemon=True)
    reader.start()

    def wait_for(marker):
        deadline = time.monotonic() + 90
        while time.monotonic() < deadline:
            try:
                line = events.get(timeout=1)
            except queue.Empty:
                if log.poll() is not None:
                    raise RuntimeError("Android log stream exited before fixture completion")
                continue
            print(line, flush=True)
            if "bgfx synthetic parity: FAIL" in line or "bgfx initialization failed" in line:
                raise RuntimeError("Android bgfx parity failed")
            if marker in line:
                return
        raise RuntimeError(f"Timed out waiting for {marker}")

    try:
        run(*launch)
        for cycle in range(1, 3):
            wait_for(f"bgfx Android lifecycle: READY {cycle}")
            run("shell", "input", "keyevent", "KEYCODE_HOME")
            time.sleep(2)
            run(*launch)
        wait_for("bgfx synthetic parity: PASS")
    finally:
        log.terminate()
        try:
            log.wait(timeout=5)
        except subprocess.TimeoutExpired:
            log.kill()
            log.wait()
        reader.join(timeout=5)
        log.stdout.close()
        run("shell", "am", "force-stop", "com.gex.port")


if __name__ == "__main__":
    main()
