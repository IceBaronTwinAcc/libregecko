set pagination off
set confirm off
break gex_present_frame_sized
condition 1 gGameFrameCounter >= 90
break abort
break PPCExcptDefaultPanicFn
break exit
continue
python
import json
import os
from pathlib import Path
import subprocess
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
inferior = gdb.selected_inferior()

def value(expression):
    return int(gdb.parse_and_eval(expression))

def coherent(expression):
    item = gdb.parse_and_eval(expression)
    address = int(item.address)
    start = address & ~31
    size = ((address + item.type.sizeof + 31) & ~31) - start
    gdb.execute(f"call ((void (*)(void*, unsigned int))PPCDCacheFlushAsync)((void*){start}, {size})",
                to_string=True)
    return gdb.parse_and_eval(expression)

def retraces():
    return int(coherent("'video.c'::retraceCount"))

def capture(name, expect_black):
    subprocess.run(
        [os.environ["GEX_WII_PYTHON"], "-c",
         "import sys; from PIL import ImageGrab; image = ImageGrab.grab().convert('RGB'); "
         "image.save(sys.argv[1]); w, h = image.size; "
         "black = image.crop((w//4, h//4, 3*w//4, 3*h//4)).getbbox() is None; "
         "assert black == (sys.argv[2] == 'True'), 'Unexpected displayed shutdown image'",
         str(state / name), str(expect_black)], check=True)

assert gdb.newest_frame().name() == "gex_present_frame_sized", "Did not reach title presentation"
assert value("gCurrentLevelIndex") == 63, "Expected the title screen before shutdown"
coherent("'(anonymous namespace)::display'")
window = gdb.parse_and_eval("'(anonymous namespace)::display'").cast(
    gdb.lookup_type("(anonymous namespace)::WiiVideoWindow").pointer()).dereference()
coherent(f"*((char (*)[{window.type.sizeof}]){int(window.address)})")
buffers = [int(window["buffers"][index]) for index in range(2)]
black = b"\x10\x80" * (640 * 240)
assert any(bytes(inferior.read_memory(address, len(black))) != black for address in buffers), (
    "Shutdown test did not start with a visible game image")
capture("shutdown-before-gx.png", False)
gdb.execute("disable 1")
clear_break = gdb.Breakpoint("VIDEO_ClearFrameBuffer", internal=True)
black_break = gdb.Breakpoint("VIDEO_SetBlack", internal=True)
free_break = gdb.Breakpoint("free", internal=True)
free_break.enabled = False
cleared, released = [], []
blank_requested = False
last_clear = None
controller = os.environ.get("GEX_WII_CONTROLLER", "gamecube")
with (state / "user/Pipes/Gex").open("w") as pipe:
    pipe.write("PRESS Z\nPRESS START\n" if controller == "gamecube" else "PRESS L\n")
    pipe.flush()
    for step in range(100):
        gdb.execute("continue", to_string=True)
        function = gdb.newest_frame().name()
        if function == "VIDEO_ClearFrameBuffer":
            address = value("$r4") & 0x3fffffff
            assert address in [buffer & 0x3fffffff for buffer in buffers], "Cleared an unexpected framebuffer"
            assert not blank_requested, "Framebuffer clear happened after video blanking"
            assert value("$r5") == 0x10801080, "Framebuffer clear did not request YUYV black"
            cleared.append(address)
            last_clear = retraces()
        elif function == "VIDEO_SetBlack":
            assert value("$r3") == 1, "Shutdown unexpectedly enabled video"
            assert set(cleared) == {buffer & 0x3fffffff for buffer in buffers}, (
                "Shutdown did not clear both display buffers before blanking")
            for index, address in enumerate(buffers):
                image = bytes(inferior.read_memory(address, len(black)))
                (state / f"shutdown-{index}-xfb.yuyv").write_bytes(image)
                assert image == black, f"Shutdown XFB {index} still contains game pixels or corruption"
            scanned = (retraces() - last_clear) & 0xffffffff
            assert scanned >= 2, "Shutdown did not scan a complete black frame before blanking"
            capture("shutdown-gx.png", True)
            blank_requested = True
            free_break.enabled = True
        elif function == "free":
            address = value("$r3")
            if address in buffers:
                assert blank_requested, "Released a framebuffer before blanking"
                assert int(coherent("'video.c'::HorVer")["black"]) == 1, "Framebuffer released with video enabled"
                assert int(coherent("'video.c'::flushFlag")) == 0, "Video blanking has not latched"
                registers = coherent("'video.c'::shdw_regs")
                assert int(registers[0]) >> 4 == 0, "Video still has active display lines"
                released.append(address)
        elif function == "exit":
            assert blank_requested and set(released) == set(buffers), "Incomplete video shutdown"
            assert int(coherent("gAudioDevice")) == 0, "Audio device not released"
            assert int(coherent("'(anonymous namespace)::display'")) == 0, "Video window is still bound"
            (state / "shutdown.json").write_text(json.dumps({
                "controller": controller, "cleared": cleared, "released": released,
                "black_scanout_retraces": scanned, "video_blanking_latched": True,
            }, indent=2))
            print("WII SMOKE PASS: both XFBs black, full black-frame scanout, latched VI blanking before free, clean exit",
                  flush=True)
            break
        else:
            gdb.execute("bt")
            raise RuntimeError(f"Unexpected shutdown stop: {function}")
    else:
        raise RuntimeError("Shutdown did not finish")
gdb.execute("disconnect")
end
quit
