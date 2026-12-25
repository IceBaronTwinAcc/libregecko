python
import json
import os
from pathlib import Path
import struct
import gdb

def camera_value(expression):
    return int(gdb.parse_and_eval(expression))

def camera_tick():
    gdb.execute("continue", to_string=True)
    if gdb.newest_frame().name() != "gex_present_frame_sized":
        gdb.execute("bt")
        raise RuntimeError("Camera activation crashed or exited")

inferior = gdb.selected_inferior()
camera_types = [116]
assert camera_types, "Camera object definitions missing"
print("CAMERA types:", camera_types, flush=True)
candidates = []
for tracker_index in range(camera_value("gObjectIntroTrackerCount")):
    tracker = gdb.parse_and_eval(f"M1_ObjectIntroTrackerTable[{tracker_index}]")
    count = int(tracker.dereference()["count"])
    assert 0 <= count < 10000, "Invalid intro tracker count"
    entries = int(tracker.dereference()["objects"])
    for index in range(count):
        address = entries + index * 16
        position, flags, group, unused = struct.unpack(
            "<4I", bytes(inferior.read_memory(address, 16)))
        if flags & 0x3fff in camera_types and position >> 16 == 7035 and position & 0xffff == 380:
            candidates.append((address, int(tracker), flags))
assert candidates, "No retail cameras in the gameplay level"
address, tracker, flags = candidates[0]
if not flags & 0x8000:
    gdb.execute(f"call GOB_AddMapObject((unsigned char *){address}, (ObjectIntroTracker *){tracker})",
                to_string=True)
camera = None
for list_index in range(10):
    cursor = gdb.parse_and_eval(f"gLevelObjectLists[{list_index}].head").cast(gdb.lookup_type("GXObject").pointer())
    for unused in range(1000):
        item = cursor.dereference()
        if not int(item["gob_next"]):
            break
        if int(item["gob_type"]) in camera_types and int(item["gob_intro"]) == address:
            camera = int(cursor)
        cursor = item["gob_next"]
    else:
        raise RuntimeError("Object list did not terminate")
assert camera, "Retail camera was not introduced"
gdb.execute(f"set $camera = (GXObject *){camera}", to_string=True)
gdb.Breakpoint("SCRIPT_ExitScriptError", internal=True)
level = gdb.parse_and_eval("gBlockAnims").dereference()
def little_word(address):
    return int.from_bytes(bytes(inferior.read_memory(address, 4)), "little")

def little_half(address):
    return int.from_bytes(bytes(inferior.read_memory(address, 2)), "little")

def resolve(link):
    assert link, "Missing retail map link"
    return int(level["sectors"][link >> 20 & 0x7ff]) + (link & 0xffffe)

map_address = int(level["map"])
rows_address = int(level["block_row_links"])
def expected_switch():
    cells_expected = {}
    switched_cells = 0
    for slot in range(little_word(map_address + 12) * little_word(map_address + 16)):
        link = little_word(map_address + 44 + slot * 4)
        if not link:
            continue
        block = resolve(link)
        for cell in range(64):
            cell_address = block + 8 + cell * 2
            tile = little_half(cell_address)
            wall = resolve(little_word(rows_address + (tile >> 5) * 4)) + (tile & 31) * 16
            attribute = little_half(wall + 6)
            group = camera_value(f"gTileAttributeTable[{attribute * 8}]") >> 20 & 3
            target = little_half(wall + 10) if group == 1 else tile
            cells_expected[cell_address] = target
            switched_cells += target != tile
    assert switched_cells > 0, "The retail camera has no matching switch blocks"
    return cells_expected, switched_cells

initial_count = camera_value("gSwitchBlockGroupOnePressCount")
initial_state = camera_value("gSwitchBlockGroupOneState")
# Put the player beside the retail camera; normal gameplay performs the collision.
for axis in ("x", "y"):
    gdb.execute(f"set gPlayerObject->gob_{axis}pos = $camera->gob_{axis}pos", to_string=True)
    gdb.execute(f"set gPlayerObject->gob_{axis}old = $camera->gob_{axis}pos", to_string=True)
    gdb.execute(f"set gPlayerObject->gob_{axis}Vel = 0", to_string=True)
gdb.execute("set gCameraXPosition = $camera->gob_xpos - 0xa00000", to_string=True)
gdb.execute("set gCameraYPosition = $camera->gob_ypos - 0x780000", to_string=True)
pipe_camera = os.open(Path(os.environ["GEX_WII_SMOKE_DIR"]) / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)
metrics = []
for activation in range(2):
    cells_expected, switched_cells = expected_switch()
    os.write(pipe_camera, b"PRESS Z\n")
    for index in range(121):
        if index == 12:
            os.write(pipe_camera, b"RELEASE Z\n")
        camera_tick()
    assert camera_value("gSwitchBlockGroupOnePressCount") == initial_count + activation + 1, (
        "Camera whip did not trigger exactly one switch")
    expected_state = not initial_state if activation == 0 else initial_state
    assert camera_value("gSwitchBlockGroupOneState") == expected_state, "Camera switch state was not toggled"
    for cell_address, expected in cells_expected.items():
        assert little_half(cell_address) == expected, f"Incorrect switch tile at {cell_address:#x}"
    screenshot(f"camera-activation-{activation + 1}")
    metrics.append({"activation": activation + 1, "switched_cells": switched_cells,
                    "checked_cells": len(cells_expected)})
os.close(pipe_camera)
(Path(os.environ["GEX_WII_SMOKE_DIR"]) / "camera.json").write_text(json.dumps({
    "level": camera_value("gCurrentLevelIndex"), "type": camera_value("$camera->gob_type"),
    "switch_group": 1, "activations": metrics,
}, indent=2))
print(f"WII CAMERA PASS: two retail camera whips, switch state in both directions, "
      f"{len(cells_expected)} exact map cells per activation and continued gameplay", flush=True)
end
