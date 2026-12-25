set pagination off
set confirm off
break gex_present_frame_sized
condition 1 gGameFrameCounter >= 90
commands 1
silent
end
break abort
break PPCExcptDefaultPanicFn
break exit
continue
condition 1
python
import os
from pathlib import Path
import re
import struct
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
pipe = os.open(state / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)
nunchuk = os.environ["GEX_WII_CONTROLLER"] == "nunchuk"

def value(expression):
    expression = re.sub(r"\b(g_[a-z_]+|kVideoOptions)\b", r"'(anonymous namespace)::\1'", expression)
    return int(gdb.parse_and_eval(expression))

def tick(count=1):
    for unused in range(count):
        gdb.execute("continue", to_string=True)
        assert gdb.newest_frame().name() == "gex_present_frame_sized", "Unexpected menu exit or crash"

def wait(expression):
    for unused in range(240):
        if value(expression):
            return
        tick()
    capture("options-timeout")
    print(gdb.execute("p gInputControllers", to_string=True), flush=True)
    print("Menu state:", {key: value(key) for key in ("g_options_page", "g_options_cursor", "g_fade_state",
          "gCurrentLevelIndex", "gGameFrameCounter", "gMainMenuOptionsFadePending", "gLevelMapPasswordRestoreMode")}, flush=True)
    raise RuntimeError("Menu transition timed out: " + expression)

def pulse(button):
    if nunchuk and button == "B":
        button = "B" if value("g_settings.controller_profiles[0].pad[14][0]") == 8192 else "Y"
    if nunchuk and button in ("D_LEFT", "D_RIGHT", "D_UP", "D_DOWN"):
        x = {"D_LEFT": 0, "D_RIGHT": 1}.get(button, 0.5)
        y = {"D_DOWN": 0, "D_UP": 1}.get(button, 0.5)
        os.write(pipe, f"SET MAIN {x} {y}\n".encode())
        tick(12)
        os.write(pipe, b"SET MAIN 0.5 0.5\n")
    else:
        os.write(pipe, f"PRESS {button}\n".encode())
        tick(12)
        os.write(pipe, f"RELEASE {button}\n".encode())
    tick(12)

def settled():
    tick(4)
    wait("g_fade_state == 0 && !gObjectPalWaitFadeStateFlag && g_controls_tab_fade_state == 0"
         " && gGameFrameCounter > gLevelMapPasswordExpiryFrame")

def capture(name):
    width = value("width")
    data = bytes(gdb.selected_inferior().read_memory(value("pixels"), 1024 * 224 * 2))
    rgb = bytearray()
    for y in range(224):
        for x in range(width):
            pixel = struct.unpack_from(">H", data, (y * 1024 + x) * 2)[0]
            rgb.extend(((pixel >> shift & 31) << 3) | ((pixel >> shift & 31) >> 2) for shift in (0, 5, 10))
    (state / (name + ".ppm")).write_bytes(f"P6\n{width} 224\n255\n".encode() + rgb)

gdb.execute("set variable gMainMenuOptionsFadePending = 1", to_string=True)
wait("gMainMenuOptionsFadePending == 0")
settled()
assert value("sizeof(kVideoOptions) / sizeof(kVideoOptions[0])") == 3, "Desktop-only video options remain"
assert [value(f"kVideoOptions[{i}]") for i in range(3)] == [2, 7, 10], "Unexpected Wii video options"
pulse("A")
wait("g_options_page == 1")
settled()
capture("options-video")
pulse("B")
wait("g_options_page == 0")
settled()
pulse("D_DOWN")
pulse("D_DOWN")
pulse("A")
wait("g_options_page == 4")
settled()
expected_tab = {"nunchuk": 0, "gamecube": 1, "classic": 2}[os.environ["GEX_WII_CONTROLLER"]]
assert value("g_controls_tab") == expected_tab, "Controls did not select the connected controller family"
labels = gdb.parse_and_eval("(char **)&'(anonymous namespace)::render_page(GXObject*)::kTabLabels'")
assert [labels[index].string() for index in range(3)] == ["Nunchuck", "Gamecube", "Classic"], (
    "Incorrect Wii controller tab labels")
if nunchuk:
    memory = value("(void *)malloc(4)")
    assert memory, "Input capture allocation failed"
    try:
        for index, direction in enumerate(("UP", "DOWN", "LEFT", "RIGHT")):
            for analog in (False, True):
                code = 1 << (index + (16 if analog else 0))
                gdb.execute("call gex_input_capture_controller(1)", to_string=True)
                if analog:
                    x = {"LEFT": 0, "RIGHT": 1}.get(direction, 0.5)
                    y = {"DOWN": 0, "UP": 1}.get(direction, 0.5)
                    os.write(pipe, f"SET MAIN {x} {y}\n".encode())
                else:
                    os.write(pipe, f"PRESS D_{direction}\n".encode())
                tick(12)
                assert value(f"gex_input_capture_poll((unsigned int *){memory})") == 1, "Direction not captured"
                assert value(f"*(unsigned int *){memory}") == code, "Stick and D-pad capture codes were merged"
                if analog:
                    os.write(pipe, b"SET MAIN 0.5 0.5\n")
                else:
                    os.write(pipe, f"RELEASE D_{direction}\n".encode())
                tick(12)
        assert value("gex_input_bindings_apply(&g_settings.controller_profiles[0], 1, 4, 1, 1, 1)") == 1
        for analog, expected in ((True, 1), (False, 1 << 4)):
            os.write(pipe, b"SET MAIN 0.5 1\n" if analog else b"PRESS D_UP\n")
            tick(12)
            assert value("g_live_actions[1]") & ((1 << 0) | (1 << 4)) == expected, (
                "Rebinding D-pad changed the Nunchuck stick action")
            os.write(pipe, b"SET MAIN 0.5 0.5\n" if analog else b"RELEASE D_UP\n")
            tick(12)
        assert value("gex_settings_save()") == 1 and value("gex_settings_reload()") == 1
        assert value("g_settings.controller_profiles[0].pad[0][0]") == 1 << 16, "Stick binding did not persist"
        assert value("g_settings.controller_profiles[0].pad[4][1]") == 1, "D-pad binding did not persist"
        gdb.execute("call gex_input_bindings_set_controller_preset("
                    "&'(anonymous namespace)::g_settings'.controller_profiles[0], 1, 0)",
                    to_string=True)
        gdb.execute("set variable '(anonymous namespace)::g_options_cursor' = 0", to_string=True)
        settled()
        capture("options-nunchuck-directions")
        print("WII INPUT PASS: eight distinct directions, independent remapping and FAT persistence", flush=True)
    finally:
        gdb.execute("call gex_input_capture_cancel()", to_string=True)
        gdb.execute(f"call (void)free((void *){memory})", to_string=True)
profiles = (1, 2, 3)
expected = {}
presets = {}
for index in range(3):
    tab = value("g_controls_tab")
    profile = profiles[tab]
    pulse("D_UP")
    assert value("g_options_cursor") == (21 if tab == 1 else 20), "Incorrect controller-family row list"
    pulse("D_DOWN")
    assert value("g_options_cursor") == 0, "Controls navigation did not wrap"
    for unused in range(tab + 1):
        pulse("A")
    presets[profile] = (tab + 1) % 3
    assert value(f"gex_input_bindings_detect_controller_preset(&g_settings.controller_profiles[{profile - 1}], {profile})") == presets[profile]
    gdb.execute("set variable '(anonymous namespace)::g_options_cursor' = 17", to_string=True)
    for unused in range(tab + 1):
        pulse("A")
    expected[profile] = 30 + 5 * (tab + 1)
    assert value(f"g_settings.controller_profiles[{profile - 1}].pad_deadzone") == expected[profile]
    capture("options-controls-" + str(tab))
    pulse("D_RIGHT")
    settled()
assert value("g_settings.bindings.pad_deadzone") == 30, "Wii editing changed the shared controller profile"
assert value("gex_settings_reload()") == 1, "Controller settings were not saved to FAT storage"
for profile, deadzone in expected.items():
    assert value(f"g_settings.controller_profiles[{profile - 1}].pad_deadzone") == deadzone, "Profile settings leaked or failed to persist"
    assert value(f"gex_input_bindings_detect_controller_preset(&g_settings.controller_profiles[{profile - 1}], {profile})") == presets[profile], "Controller bindings failed to persist"
pulse("B")
wait("g_options_page == 0")
settled()
pulse("D_DOWN")
pulse("A")
wait("g_options_page == 3")
settled()
pulse("D_UP")
assert value("g_options_cursor") == 4, "Wii FMV options were not restored"
capture("options-misc")
company, intro = value("g_settings.company_logos"), value("g_settings.intro")
levels, level_map = value("g_settings.hints_in_levels"), value("g_settings.hints_on_level_map")
pulse("D_DOWN")
pulse("A")
assert value("g_settings.company_logos") == 1 - company
pulse("D_DOWN")
pulse("A")
assert value("g_settings.intro") == 1 - intro
pulse("D_DOWN")
pulse("A")
assert value("g_settings.hints_in_levels") == 1 - levels
assert value("g_settings.hints_on_level_map") == level_map
pulse("D_DOWN")
pulse("A")
assert value("g_settings.hints_on_level_map") == 1 - level_map
assert value("g_settings.company_logos") == 1 - company and value("g_settings.intro") == 1 - intro
os.close(pipe)
print("WII SMOKE PASS: Wii-only options, three controller tabs, independent bindings/deadzones and FAT persistence", flush=True)
gdb.execute("disconnect")
end
quit
