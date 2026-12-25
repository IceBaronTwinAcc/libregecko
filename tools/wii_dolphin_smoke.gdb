set pagination off
set confirm off
set breakpoint pending on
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
import json
from pathlib import Path
import struct
import subprocess
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
pipe = os.open(state / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)
held = set()
controller = os.environ.get("GEX_WII_CONTROLLER", "gamecube")
nunchuk = controller == "nunchuk"
remote = controller != "gamecube"

def value(expression):
    return int(gdb.parse_and_eval(expression))

def buttons(*requested):
    global held
    requested = set(requested)
    if remote:
        x = (int("D_RIGHT" in requested) - int("D_LEFT" in requested) + 1) / 2
        y = (int("D_UP" in requested) - int("D_DOWN" in requested) + 1) / 2
        os.write(pipe, f"SET MAIN {x} {y}\n".encode())
        requested -= {"D_UP", "D_DOWN", "D_LEFT", "D_RIGHT"}
        requested = {key.replace("FACE_", "D_") for key in requested}
    if controller == "classic":
        os.write(pipe, f"SET L {int('LT' in requested)}\nSET R {int('RT' in requested)}\n".encode())
        os.write(pipe, f"SET C {1 if 'BACK' in requested else 0.5} 0.5\n".encode())
        requested -= {"LT", "RT", "BACK"}
        requested = {{"ZL": "Z", "ZR": "R"}.get(key, key) for key in requested}
    for key in sorted(held - requested):
        os.write(pipe, f"RELEASE {key}\n".encode())
    for key in sorted(requested - held):
        os.write(pipe, f"PRESS {key}\n".encode())
    held = requested

def screenshot(name):
    address = value("pixels")
    width = value("width")
    raw = bytes(gdb.selected_inferior().read_memory(address, 1024 * 224 * 2))
    rgb = bytearray()
    for y in range(224):
        for x in range(width):
            pixel = struct.unpack_from(">H", raw, (y * 1024 + x) * 2)[0]
            for shift in (0, 5, 10):
                component = (pixel >> shift) & 31
                rgb.append((component << 3) | (component >> 2))
    (state / (name + ".ppm")).write_bytes(f"P6\n{width} 224\n255\n".encode() + rgb)
    window = gdb.parse_and_eval("display").cast(
        gdb.lookup_type("(anonymous namespace)::WiiVideoWindow").pointer()).dereference()
    mode = window["mode"].dereference()
    video = {key: int(mode[key]) for key in
             ("fbWidth", "efbHeight", "xfbHeight", "viHeight", "viYOrigin", "viTVMode", "xfbMode")}
    assert video["fbWidth"] == 640 and video["efbHeight"] == video["xfbHeight"] == 240, "Expected 640x240 buffers"
    assert video["viTVMode"] & 3 == 1 and video["viHeight"] == 480, "Expected 240p double-strike timing"
    assert video["xfbMode"] == 0 and not bool(mode["field_rendering"]), "Interlaced field rendering is enabled"
    video["wide"] = bool(window["display_wide"])
    (state / "video-mode.json").write_text(json.dumps(video, indent=2))
    if name == "gameplay":
        stride = video["fbWidth"] * 2
        xfb = bytes(gdb.selected_inferior().read_memory(
            window["buffers"][int(window["current"])], stride * video["xfbHeight"]))
        (state / "gameplay-xfb.yuyv").write_bytes(xfb)
        top = (video["xfbHeight"] - 224) // 2
        assert len({xfb[y * stride:(y + 1) * stride] for y in range(top, top + 224)}) > 20, (
            "GX integer-scaling check captured an empty image")
        borders = xfb[:top * stride] + xfb[(top + 224) * stride:]
        assert all(y == 16 for y in borders[::2]), "GX presentation did not leave black integer-scaling borders"
    subprocess.run(
        [os.environ["GEX_WII_PYTHON"], "-c",
         "import sys; from PIL import ImageGrab; ImageGrab.grab().save(sys.argv[1])",
         str(state / (name + "-gx.png"))], check=True,
    )

def hub_button():
    objects = {}
    object_type = gdb.lookup_type("GXObject").pointer()
    for index in range(10):
        cursor = gdb.parse_and_eval(f"gLevelObjectLists[{index}].head").cast(object_type)
        for unused in range(1000):
            item = cursor.dereference()
            if not int(item["gob_next"]):
                break
            kind = int(item["gob_type"])
            if kind in (220, 221):
                objects[kind, int(item["gob_work0"])] = item
            cursor = item["gob_next"]
        else:
            raise RuntimeError("Object list did not terminate")
    current = value("gPlayerObject->gob_work1") & 0xffff
    queue, seen = [(current, None)], {current}
    for node, first in queue:
        tv = objects.get((220, node))
        if tv is None:
            continue
        destination = int(tv["gob_work1"])
        if (0 <= destination < 55 and destination != value("gCurrentLevelIndex")
                and value(f"gLevelRemoteCollectionFlags[{destination}]") & 1):
            return first or "A"
        for index, direction in enumerate(("D_LEFT", "D_RIGHT", "D_UP", "D_DOWN"), start=4):
            path = objects.get((221, int(tv[f"gob_work{index}"])))
            if path is not None:
                target = int(path["gob_work1"])
                target_tv = objects.get((220, target))
                if target_tv is None:
                    continue
                target_level = int(target_tv["gob_work1"])
                if (int(target_tv["gob_work3"]) & 0x200 and target_level >= 0
                        and not value(f"gLevelRemoteCollectionFlags[{target_level}]") & 1):
                    continue
                if target not in seen:
                    seen.add(target)
                    queue.append((target, first or direction))
    raise RuntimeError("No accessible gameplay TV found from the initial hub")

stage, ticks = "title", 0
audio_cursor = None
if os.environ.get("GEX_WII_SMOKE_SCENARIO") == "camera":
    gdb.execute("set gCurrentLevelIndex = 1", to_string=True)
    gdb.execute("set gLevelTransitionRequested = 1", to_string=True)
for step in range(2000):
    function = gdb.newest_frame().name()
    if function != "gex_present_frame_sized":
        gdb.execute("bt")
        raise RuntimeError(f"Unexpected stop in {function}, stage={stage}")
    level, frame = value("gCurrentLevelIndex"), value("gGameFrameCounter")
    if step % 60 == 0:
        print(f"WII stage={stage} level={level} frame={frame}", flush=True)
    if stage == "title":
        if level == 63:
            buttons(*(["A"] if step % 16 < 8 else []))
        elif value("gGameWorldFreezeCount"):
            buttons(*(["A"] if step % 16 < 8 else []))
        else:
            buttons()
        if level != 63 and value("gPlayerObject") and frame >= 30:
            screenshot("hub")
            stage, ticks = "enter-level", 0
    elif stage == "enter-level":
        if value("gGameWorldFreezeCount"):
            buttons(*(["A"] if step % 16 < 8 else []))
        elif value("gLevelM1EnterLevelStateFlag") and value("gPlayerObject") and value("gGameLevelFlowState") == 1:
            if value("gPlayerObject->gob_work0") == 0 and value("gPlayerObject->gob_work3") == 0:
                action = hub_button()
                buttons(*([action] if step % 16 < 8 else []))
            else:
                buttons()
        else:
            buttons(*(["A"] if value("gGameWorldFreezeCount") and step % 16 < 8 else []))
        if (not value("gLevelM1EnterLevelStateFlag") and value("gPlayerObject") and frame >= 60
                and not value("gGameWorldFreezeCount") and value("gGameLevelFlowState") == 1):
            screenshot("level")
            assert value("music_stream_audio_buffer") != 0, "Music buffer missing"
            audio_cursor = value("music_stream_audio_buffer->cursor")
            audio_type = gdb.lookup_type("(anonymous namespace)::WiiPcmOutput")
            output = gdb.parse_and_eval("gAudioDevice->output._M_ptr").cast(audio_type.pointer()).dereference()
            samples = bytes(gdb.selected_inferior().read_memory(
                output["buffers"].address, output["buffers"].type.sizeof))
            assert any(samples), "ASND mix buffers contain only silence"
            (state / "audio-stereo16be.pcm").write_bytes(samples)
            if nunchuk:
                checks = [("FACE_UP", 1 << 0), ("FACE_DOWN", 1 << 1),
                          ("FACE_LEFT", 1 << 2), ("FACE_RIGHT", 1 << 3),
                          ("D_UP", 1 << 16), ("D_DOWN", 1 << 17),
                          ("D_LEFT", 1 << 18), ("D_RIGHT", 1 << 19),
                          ("A", 1 << 4), ("B", 1 << 13), ("Z", 1 << 12), ("X", 1 << 10)]
            elif controller == "classic":
                checks = [("FACE_UP", 1 << 0), ("FACE_DOWN", 1 << 1),
                          ("FACE_LEFT", 1 << 2), ("FACE_RIGHT", 1 << 3),
                          ("A", 1 << 4), ("B", 1 << 6), ("X", 1 << 5), ("Y", 1 << 7),
                          ("START", 1 << 8), ("BACK", 1 << 9),
                          ("ZL", 1 << 10), ("ZR", 1 << 11), ("LT", 1 << 12), ("RT", 1 << 13)]
            if remote:
                profile = 1 if nunchuk else 3
                assert value("gex_input_controller_profile()") == profile, "Incorrect connected controller profile"
                check_index = 0
                scratch = value("(void *)malloc(4)")
                assert scratch, "Controller verification allocation failed"
                gdb.execute(f"call gex_input_capture_controller({profile})")
                stage, ticks = "input-check", 0
                buttons(checks[check_index][0])
            else:
                start_x = value("gPlayerObject->gob_xpos")
                stage, ticks = "move", 0
                buttons("D_RIGHT")
    elif stage == "input-check":
        ticks += 1
        if ticks >= 12:
            button, expected = checks[check_index]
            assert value(f"gex_input_capture_poll((uint32_t *){scratch})") == 1, f"No {controller} input for {button}"
            actual = struct.unpack(">I", bytes(gdb.selected_inferior().read_memory(scratch, 4)))[0]
            assert actual == expected, f"{controller} {button}: {actual:#x} != {expected:#x}"
            check_index += 1
            ticks = 0
            if check_index < len(checks):
                gdb.execute(f"call gex_input_capture_controller({profile})")
                buttons(checks[check_index][0])
            else:
                gdb.execute(f"call (void)free((void *){scratch})")
                # Suppress gameplay until the extension's delayed reports release the captured buttons.
                gdb.execute(f"call gex_input_capture_controller({profile})")
                stage = "input-release"
                buttons()
    elif stage == "input-release":
        ticks += 1
        if ticks >= 12 and value("WPAD_ButtonsHeld(0)") == 0:
            gdb.execute("call gex_input_capture_cancel()")
            start_x = value("gPlayerObject->gob_xpos")
            stage, ticks = "move", 0
            buttons("D_RIGHT")
        elif ticks >= 60:
            raise RuntimeError("Captured extension buttons did not release")
    elif stage == "move":
        ticks += 1
        if ticks >= 30:
            assert value("gPlayerObject->gob_xpos") > start_x, (
                f"Controller movement failed: {controller}, level={level}, "
                f"x={start_x}->{value('gPlayerObject->gob_xpos')}, "
                f"state={value('gPlayerObject->gob_state')}, xvel={value('gPlayerObject->gob_xVel')}")
            assert value("music_stream_audio_buffer->cursor") != audio_cursor, "Music cursor stalled"
            start_y = value("gPlayerObject->gob_ypos")
            min_y = start_y
            stage, ticks = "jump", 0
            buttons("A")
    elif stage == "jump":
        ticks += 1
        min_y = min(min_y, value("gPlayerObject->gob_ypos"))
        if ticks == 6:
            buttons()
        if ticks >= 36:
            assert min_y < start_y, "Controller jump failed"
            screenshot("gameplay")
            stage, ticks = "pause", 0
            buttons("START")
    elif stage == "pause":
        ticks += 1
        if ticks == 8:
            buttons()
        if ticks == 15:
            paused_frame = frame
        if ticks >= 30:
            screenshot("pause")
            active = value("gex_pause_menu_active()")
            assert active == 1 and frame == paused_frame, (
                f"Pause did not freeze gameplay: active={active}, frame={frame}, expected={paused_frame}")
            stage, ticks = "resume", 0
            buttons("START")
    elif stage == "resume":
        ticks += 1
        if ticks == 8:
            buttons()
        if ticks >= 40:
            assert value("gGraphicsRedrawRequested") == 0 and frame > paused_frame, "Resume failed"
            if os.environ.get("GEX_WII_SMOKE_SCENARIO") == "camera":
                buttons()
                gdb.execute("source " + os.environ["GEX_WII_CAMERA_SCRIPT"])
            if os.environ.get("GEX_WII_SMOKE_SCENARIO") == "endian":
                buttons()
                gdb.execute("source " + os.environ["GEX_WII_ENDIAN_SCRIPT"])
            assert value("gex_save_commit_slot(0)") == 1, "FAT save write failed"
            scratch = value("(void *)malloc(32)")
            assert scratch, "Save verification allocation failed"
            assert value(f"gex_save_export_password(0, (char *){scratch})") == 1, "Saved slot missing"
            password = bytes(gdb.selected_inferior().read_memory(scratch, 9))
            assert value(f"gex_save_get_slot_summary(0, (GexSaveSlotSummary *){scratch + 12})") == 1
            summary = bytes(gdb.selected_inferior().read_memory(scratch + 12, 20))
            assert value("gex_save_reload()") == 1, "FAT save reload failed"
            assert value(f"gex_save_export_password(0, (char *){scratch})") == 1, "Reloaded slot missing"
            assert bytes(gdb.selected_inferior().read_memory(scratch, 9)) == password, "Save round trip changed progress"
            assert value(f"gex_save_get_slot_summary(0, (GexSaveSlotSummary *){scratch + 12})") == 1
            assert bytes(gdb.selected_inferior().read_memory(scratch + 12, 20)) == summary, "Save summary changed"
            gdb.execute(f"call (void)free((void *){scratch})")
            aspect = value("gex_settings_get()->aspect_ratio")
            assert value("gex_settings_save()") == 1, "FAT settings write failed"
            gdb.execute(f"set variable ((GexSettings *)gex_settings_mut())->aspect_ratio = {(aspect + 1) % 3}")
            assert value("gex_settings_reload()") == 1, "FAT settings reload failed"
            assert value("gex_settings_get()->aspect_ratio") == aspect, "Settings round trip changed aspect ratio"
            buttons(*(["L"] if remote else ["Z", "START"]))
            gdb.execute("disable 1")
            gdb.execute("continue")
            assert gdb.newest_frame().name() == "exit", "Clean exit failed"
            assert value("gAudioDevice") == 0, "Audio device not released"
            print("WII SMOKE PASS: title, hub, movement, jump, pause/resume, PCM, FAT save/settings, shutdown")
            break
    gdb.execute("continue")
else:
    raise RuntimeError(f"Wii smoke presentation limit exceeded in {stage}")
os.close(pipe)
end
