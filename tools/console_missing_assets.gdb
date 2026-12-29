set pagination off
set confirm off
set breakpoint pending on
python
import os
import re
import signal
import subprocess
import sys
import threading
from pathlib import Path
import gdb

state = Path(os.environ["GEX_CONSOLE_SMOKE_DIR"])
platform = os.environ["GEX_CONSOLE_PLATFORM"]
button = os.environ["GEX_CONSOLE_BUTTON"]
sys.path.insert(0, str(Path(gdb.current_progspace().filename).parents[2] / "tools"))
deadline = threading.Timer(90, lambda: os.kill(os.getpid(), signal.SIGINT))
deadline.daemon = True
deadline.start()
gdb.Breakpoint("abort")
exit_breakpoint = gdb.Breakpoint("exit")
standard = os.environ.get("GEX_WII_VIDEO_STANDARD")
if platform == "wii" and standard:
    startup = gdb.Breakpoint("gex::VideoWindow::create()", temporary=True)
    gdb.execute("continue", to_string=True)
    config = gdb.parse_and_eval("__conf_txt_buffer")
    text = bytes(gdb.selected_inferior().read_memory(config.address, config.type.sizeof))
    text, count = re.subn(rb"VIDEO=[^\r\n]+", b"VIDEO=" + standard.encode(), text, count=1)
    assert count == 1, "Missing console video standard"
    gdb.selected_inferior().write_memory(config.address, text[:config.type.sizeof].ljust(config.type.sizeof, b"\0"))
entry = gdb.Breakpoint("show_missing_assets")
gdb.execute("continue")
assert "show_missing_assets" in gdb.newest_frame().name(), "Startup exited before displaying the message"
expected = {"wii": "sd:/apps/gex/Gex", "gamecube": "carda:/apps/gex/Gex",
            "wiiu": "/vol/external01/wiiu/apps/gex/Gex"}[platform]
assert gdb.parse_and_eval("directory").string() == expected, "Incorrect installation directory"
entry.delete()
if platform != "wiiu":
    video = gdb.Breakpoint("VIDEO_Configure")
    gdb.execute("continue", to_string=True)
    assert gdb.newest_frame().name() == "VIDEO_Configure", "Console framebuffer was not configured"
    mode = gdb.parse_and_eval("(GXRModeObj*)$r3").dereference()
    capture_width, capture_height = int(mode["fbWidth"]), int(mode["xfbHeight"])
    if standard:
        assert int(mode["viTVMode"]) & ~3 in {"NTSC": (0,), "PAL": (4, 20), "MPAL": (8,)}[standard], (
            "Missing-assets screen ignored the console video standard")
    video.delete()
frame_function = "WHBProcIsRunning" if platform == "wiiu" else "PAD_ScanPads"
frame = gdb.Breakpoint(frame_function)
frame.silent = True

def tick():
    gdb.execute("continue", to_string=True)
    assert gdb.newest_frame().name().endswith(frame_function), "Missing-assets screen exited or crashed"

tick()
for _ in range(120):
    tick()
subprocess.run(
    ["python3", "-c", "import os,sys; from PIL import ImageGrab; "
     "ImageGrab.grab(xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
     str(state / "missing-assets.png")], check=True)

if platform == "wiiu":
    caller = gdb.newest_frame().older()
    while caller and "show_missing_assets" not in caller.name():
        caller = caller.older()
    assert caller, "Missing-assets display owner is unavailable"
    caller.select()
    screens = gdb.parse_and_eval("display.screens")
    for index, name in enumerate(("TV", "GamePad")):
        screen = screens[index]
        width, height = int(screen["width"]), int(screen["height"])
        stride = int(screen["size"]) // (height * 8)
        raw = bytes(gdb.selected_inferior().read_memory(int(screen["buffer"]), stride * height * 4))
        capture = state / f"missing-assets-{name}.rgba"
        capture.write_bytes(raw)
        subprocess.run(["python3", str(Path(sys.path[0]) / "console_missing_assets_pixels.py"), str(capture),
                        "--width", str(width), "--height", str(height), "--stride", str(stride),
                        "--format", "rgba"], check=True)
    gdb.newest_frame().select()
    from wiiu_cemu_smoke import keys
    keys("b")
    for _ in range(10):
        tick()
    keys()
    tick()
    keys("a" if button == "A" else "p")
else:
    caller = gdb.newest_frame().older()
    while caller and "show_missing_assets" not in caller.name():
        caller = caller.older()
    assert caller, "Missing-assets framebuffer owner is unavailable"
    caller.select()
    address = int(gdb.parse_and_eval("buffer"))
    width, height = capture_width, capture_height
    gdb.newest_frame().select()
    raw = bytes(gdb.selected_inferior().read_memory(address, width * height * 2))
    capture = state / "missing-assets.yuyv"
    capture.write_bytes(raw)
    subprocess.run(["python3", str(Path(sys.path[0]) / "console_missing_assets_pixels.py"), str(capture),
                    "--width", str(width), "--height", str(height), "--format", "yuyv"], check=True)
    fifo = os.open(state / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)
    wrong = "A" if os.environ.get("GEX_WII_CONTROLLER") == "classic" else "B"
    os.write(fifo, f"PRESS {wrong}\n".encode())
    for _ in range(10):
        tick()
    os.write(fifo, f"RELEASE {wrong}\n".encode())
    tick()
    mapped = "START" if button == "Start" else (
        "B" if os.environ.get("GEX_WII_CONTROLLER") == "classic" else "A")
    os.write(fifo, f"PRESS {mapped}\n".encode())

frame.delete()
if platform == "wiiu":
    cleanup = gdb.Breakpoint("MissingAssetsDisplay::~MissingAssetsDisplay", temporary=True)
    gdb.execute("continue", to_string=True)
    assert gdb.newest_frame().name().endswith("MissingAssetsDisplay::~MissingAssetsDisplay"), (
        "Wii U did not release its display")
gdb.execute("continue", to_string=True)
assert gdb.newest_frame().name() == "exit", "Confirmation did not return to the loader"
assert int(gdb.parse_and_eval("$r3")) == 1, "Missing-assets startup returned the wrong status"
if platform != "wiiu":
    os.write(fifo, f"RELEASE {mapped}\n".encode())
    os.close(fifo)
deadline.cancel()
print(f"CONSOLE MISSING ASSETS PASS: {platform}, directory={expected}, persistent for 120 frames, "
      f"{button} dismissal and loader return", flush=True)
end
quit
