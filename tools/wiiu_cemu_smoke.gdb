set pagination off
set confirm off
set breakpoint pending on
python
import os, signal, threading
deadline = threading.Timer(60, lambda: os.kill(os.getpid(), signal.SIGINT))
deadline.daemon = True
deadline.start()
end
break gex_present_frame_sized
break abort
break exit
break main
continue
bt
disable 4
tbreak gex_settings_init
continue
bt
tbreak GameMain
continue
bt
continue
python
import os
import sys
import subprocess
from pathlib import Path
import struct
import gdb

state = Path(os.environ["GEX_WIIU_SMOKE_DIR"])
sys.path.insert(0, str(state.parents[3] / "tools"))
from wiiu_cemu_smoke import keys
def value(expression):
    return int(gdb.parse_and_eval(expression))

def invoke(function, *arguments):
    # GDB's built-in inferior calls crash with Cemu's multithreaded PPC stub.
    # Run the real function on a reserved stack frame and restore the CPU state.
    registers = [f"r{i}" for i in range(32)] + ["pc", "lr", "cr", "ctr", "xer"]
    for register in registers:
        gdb.set_convenience_variable(f"gex_saved_{register}", gdb.parse_and_eval(f"${register}"))
    gdb.execute(f"set $r1 = {(value('$r1') - 16384) & ~15}", to_string=True)
    gdb.execute("set $lr = $pc", to_string=True)
    for index, argument in enumerate(arguments, start=3):
        gdb.execute(f"set $r{index} = {argument}", to_string=True)
    gdb.execute(f"set $pc = (unsigned)&{function}", to_string=True)
    gdb.execute("continue", to_string=True)
    assert value("$pc") == value("$gex_saved_pc"), f"{function} failed to return"
    result = value("$r3")
    for register in registers:
        gdb.execute(f"set ${register} = $gex_saved_{register}", to_string=True)
    return result

def tick():
    gdb.execute("continue", to_string=True)
    assert gdb.newest_frame().name() == "gex_present_frame_sized", "Wii U startup/gameplay exited or crashed"

assert gdb.newest_frame().name() == "gex_present_frame_sized", "Wii U did not reach its first frame"
for index in range(100):
    tick()
print(f"WII U first frames: level={value('gCurrentLevelIndex')}, frame={value('gGameFrameCounter')}", flush=True)
print(f"WII U joysticks: {invoke('SDL_NumJoysticks')}", flush=True)
window = gdb.parse_and_eval("'(anonymous namespace)::display'").cast(
    gdb.lookup_type("(anonymous namespace)::SdlWindow").pointer()).dereference()
controller = int(window["input"]["gamepads"]["_M_elems"][0]["controller"])
assert controller, "Wii U GamePad has no SDL controller mapping"
subprocess.run(["python3", "-c", "import os,sys; from PIL import ImageGrab; "
                "ImageGrab.grab(xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
                str(state / "cemu-title.png")], check=True)
for index in range(300):
    keys(*(["a"] if index % 16 < 8 else []))
    tick()
    if index % 60 == 0:
        print(f"WII U input: level={value('gCurrentLevelIndex')}, frame={value('gGameFrameCounter')}, "
              f"hub={value('gLevelM1EnterLevelStateFlag')}, flow={value('gGameLevelFlowState')}, "
              f"freeze={value('gGameWorldFreezeCount')}, "
              f"A={invoke('SDL_GameControllerGetButton', controller, 0)}, "
              f"B={invoke('SDL_GameControllerGetButton', controller, 1)}, "
              f"jump={value('gInputControllers.held[4]')}", flush=True)
    if (value("gCurrentLevelIndex") != 63 and value("gPlayerObject") and value("gGameFrameCounter") > 30
            and value("gLevelM1EnterLevelStateFlag") and value("gGameLevelFlowState") == 1
            and not value("gGameWorldFreezeCount")):
        break
else:
    subprocess.run(["python3", "-c", "import os,sys; from PIL import ImageGrab; "
                    "ImageGrab.grab(xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
                    str(state / "cemu-input-failure.png")], check=True)
    raise AssertionError("Wii U GamePad confirmation did not reach the hub")
keys()
print(f"WII U GamePad: reached hub {value('gCurrentLevelIndex')}", flush=True)
assert value("gAudioDevice") != 0, "Wii U PCM device is unavailable"
assert invoke("gex_settings_save") == 1, "Wii U settings save failed"
assert invoke("gex_settings_reload") == 1, "Wii U settings reload failed"
pixels = value("pixels")
width = value("width")
raw = bytes(gdb.selected_inferior().read_memory(pixels, 1024 * 224 * 2))
rgb = bytearray()
for y in range(224):
    for x in range(width):
        pixel = struct.unpack_from(">H", raw, (y * 1024 + x) * 2)[0]
        for shift in (0, 5, 10):
            component = (pixel >> shift) & 31
            rgb.append((component << 3) | (component >> 2))
(state / "hub.ppm").write_bytes(f"P6\n{width} 224\n255\n".encode() + rgb)
invoke("gex_post_window_close")
gdb.execute("disable 1")
gdb.execute("tbreak WIIU_VideoQuit")
gdb.execute("continue")
assert gdb.newest_frame().name() == "WIIU_VideoQuit", "Wii U engine shutdown failed"
assert value("gAudioDevice") == 0, "Wii U audio was not released"
assert value("'(anonymous namespace)::display'") == 0, "Wii U display was not released"
print("WII U SMOKE PASS: SDL frames, GamePad title-to-hub, PCM device, SD settings round trip, engine/audio/TLS cleanup, video exit entered", flush=True)
deadline.cancel()
end
