#!/usr/bin/env python3
"""Verify that native and Wine launches cannot inherit the desktop connection."""

import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
STATE = ROOT / "bin/Jaguar/BigPEmu"
REPORTER = """#!/usr/bin/env python3
import json
import os
import subprocess
import sys

display = subprocess.check_output(["xwininfo", "-root"], text=True)
print(json.dumps({"arguments": sys.argv[1:], "environment": dict(os.environ), "display": display}))
"""


class HeadlessIsolationTests(unittest.TestCase):
    def setUp(self):
        scratch = ROOT / "bin/Jaguar/headless-tests"
        scratch.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(dir=scratch)
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.native = self.directory / "probe-emulator"
        self.native.write_text(REPORTER)
        self.native.chmod(0o700)
        self.wine = self.directory / "wine"
        self.wine.write_text(REPORTER)
        self.wine.chmod(0o700)
        self.windows = self.directory / "probe-emulator.exe"
        self.windows.touch()

    def launch(self, executable, *arguments):
        env = os.environ | {
            "PATH": f"{self.directory}{os.pathsep}{os.environ['PATH']}",
            "GEX_BIGPEMU": str(executable),
            "GEX_BIGPEMU_CONFIG": "bin/Jaguar/headless-tests/config with spaces.bigpcfg",
            "DISPLAY": ":31337",
            "XAUTHORITY": str(self.directory / "desktop-auth"),
            "WAYLAND_DISPLAY": "wayland-desktop",
            "WAYLAND_SOCKET": "42",
            "DBUS_SESSION_BUS_ADDRESS": "unix:path=/nonexistent-desktop-bus",
            "SDL_VIDEODRIVER": "wayland",
            "SDL_AUDIODRIVER": "pulseaudio",
        }
        process = subprocess.run(
            ["sh", ROOT / "tools/run_jaguar_headless.sh", *arguments],
            cwd=ROOT,
            env=env,
            capture_output=True,
            text=True,
            timeout=30,
            check=True,
        )
        report = json.loads(process.stdout)
        actual = report["environment"]
        self.assertNotEqual(actual["DISPLAY"], env["DISPLAY"])
        self.assertTrue(Path(actual["XAUTHORITY"]).is_relative_to(STATE / "tmp"))
        for name in ("WAYLAND_DISPLAY", "WAYLAND_SOCKET", "DBUS_SESSION_BUS_ADDRESS"):
            self.assertNotIn(name, actual)
        for name, value in {
            "SDL_VIDEODRIVER": "x11",
            "SDL_AUDIODRIVER": "dummy",
            "GDK_BACKEND": "x11",
            "QT_QPA_PLATFORM": "xcb",
            "PULSE_SERVER": "/dev/null",
            "PIPEWIRE_REMOTE": "nonexistent",
        }.items():
            self.assertEqual(actual[name], value)
        self.assertEqual(Path(actual["XDG_RUNTIME_DIR"]), STATE / "headless-runtime")
        self.assertEqual(Path(actual["TMPDIR"]), STATE / "tmp")
        self.assertIn("Width: 640", report["display"])
        self.assertIn("Height: 480", report["display"])
        return report

    def test_native_uses_private_x_server(self):
        report = self.launch(self.native, "bin/Jaguar/example image.rom", "--probe-argument")
        self.assertEqual(report["arguments"][0], str(ROOT / "bin/Jaguar/example image.rom"))
        self.assertEqual(report["arguments"][-1], "--probe-argument")
        index = report["arguments"].index("-cfgpathabs")
        self.assertEqual(
            report["arguments"][index + 1],
            str(ROOT / "bin/Jaguar/headless-tests/config with spaces.bigpcfg"),
        )

    def test_wine_uses_private_x_server_and_paths(self):
        report = self.launch(self.windows, "bin/Jaguar/example image.rom")
        self.assertEqual(report["arguments"][0], str(self.windows))
        self.assertEqual(
            report["arguments"][1], "Z:" + str(ROOT / "bin/Jaguar/example image.rom").replace("/", "\\")
        )
        index = report["arguments"].index("-cfgpathabs")
        self.assertEqual(
            report["arguments"][index + 1],
            "Z:" + str(ROOT / "bin/Jaguar/headless-tests/config with spaces.bigpcfg").replace("/", "\\"),
        )
        actual = report["environment"]
        self.assertEqual(Path(actual["WINEPREFIX"]), STATE / "wine-prefix")
        for driver in ("winewayland.drv=d", "winepulse.drv=d", "winealsa.drv=d"):
            self.assertIn(driver, actual["WINEDLLOVERRIDES"])

    def test_wine_preserves_null_image_sentinel(self):
        report = self.launch(self.windows)
        self.assertEqual(report["arguments"][1], "*null")


if __name__ == "__main__":
    unittest.main()
