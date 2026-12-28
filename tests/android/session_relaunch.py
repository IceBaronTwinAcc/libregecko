#!/usr/bin/env python3
"""Exercise production Android activity teardown on an already headless emulator."""

import argparse
import subprocess
import time


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("serial", help="ADB serial of a headless, silent emulator")
    args = parser.parse_args()

    def adb(*command):
        return subprocess.check_output(
            ["adb", "-s", args.serial, *command], text=True, timeout=20
        ).strip()

    if adb("shell", "getprop", "ro.kernel.qemu") != "1":
        raise RuntimeError("This test must not run on a physical device")

    package = "com.gex.port"
    activity = f"{package}/.BgfxSessionTestActivity"
    adb("shell", "am", "force-stop", package)
    adb("logcat", "-c")

    def wait_for(check, description):
        deadline = time.monotonic() + 45
        while time.monotonic() < deadline:
            result = check()
            if result:
                return result
            time.sleep(0.2)
        raise RuntimeError(f"Timed out waiting for {description}")

    def app_pid():
        try:
            return adb("shell", "pidof", package)
        except subprocess.CalledProcessError as error:
            if error.returncode == 1:
                return ""
            raise

    def app_resumed():
        return any(
            activity in line
            for line in adb("shell", "dumpsys", "activity", "activities").splitlines()
            if "mResumedActivity:" in line or "topResumedActivity=" in line
        )

    def log():
        return adb("logcat", "-d", "-s", "SDL/APP:I")

    try:
        for session, api in enumerate((2, 2, 4, 0), 1):
            adb("logcat", "-c")
            adb("shell", "am", "start", "-n", activity, "--es", "renderer-api", str(api))
            wait_for(lambda: f"READY api={api}" in log(), "session startup")
            pid = app_pid()
            if not pid:
                raise RuntimeError("Session exited before lifecycle test")
            adb("shell", "input", "keyevent", "KEYCODE_HOME")
            wait_for(lambda: not app_resumed(), "background transition")
            time.sleep(0.5)
            if app_pid() != pid:
                raise RuntimeError("Backgrounding must not terminate the game process")
            adb("shell", "am", "start", "-n", activity)
            wait_for(lambda: "bgfx Android session: PASS" in log(), "session completion")
            wait_for(lambda: not app_pid(), "finished game process teardown")
            print(f"Session {session}: API {api}, PID {pid}, suspend/resume and teardown PASS")
    finally:
        adb("shell", "am", "force-stop", package)


if __name__ == "__main__":
    main()
