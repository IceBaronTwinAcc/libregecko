set pagination off
set confirm off
set breakpoint pending on
break abort
break PPCExcptDefaultPanicFn
break exit
break StartInputPlayback
break M1_ExitLevel
condition 5 gDemoShowing != 0
break gex_present_frame_sized
condition 6 gDemoShowing != 0 && gInputRecords->playback.playing && (gGameFrameCounter + 1) % 300 == 0
break MainMenuControllerDraw
continue
python
import json
import os
from pathlib import Path
import struct
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
completed = set()
last_checkpoint = None
active = None
interval = int(os.environ.get("GEX_DEMO_TRACE_INTERVAL", "300"))
assert interval > 0, "Invalid demo trace interval"
gdb.execute(f"condition 6 gDemoShowing != 0 && gInputRecords->playback.playing "
            f"&& (gGameFrameCounter + 1) % {interval} == 0")
attacks = {}
rez = set()
removed = set()
combat = (state / "combat.jsonl").open("w")
reference = {}
reference_ends = {}
if os.environ.get("GEX_WII_DEMO_REFERENCE"):
    for line in Path(os.environ["GEX_WII_DEMO_REFERENCE"]).read_text().splitlines():
        if line.startswith("NATIVE DEMO CHECK "):
            record = json.loads(line.split("CHECK ", 1)[1])
            reference[record["demo"], record["frame"]] = record
        elif line.startswith("NATIVE DEMO END "):
            fields = line.split()
            reference_ends[int(fields[3])] = int(fields[4].split("=")[1]) - 1
    assert set(reference_ends) == {0, 1, 2} and reference, "Incomplete native demo reference"
reference_start = {demo: min(frame for d, frame in reference if d == demo) for demo in reference_ends}
object_type = gdb.lookup_type("GXObject")
object_fields = {field.name: field.bitpos // 8 for field in object_type.fields()
                 if getattr(field, "bitpos", None) is not None}

def value(expression):
    return int(gdb.parse_and_eval(expression))

def combat_event(event, obj, **fields):
    record = {"event": event, "demo": active, "frame": value("gGameFrameCounter"),
              "object": int(obj), "type": int(obj["gob_type"]), **fields}
    combat.write(json.dumps(record) + "\n")
    combat.flush()

class AttackProbe(gdb.Breakpoint):
    def stop(self):
        obj = gdb.parse_and_eval("gob")
        if (active is not None and value("*hit") and not int(obj["gob_flashTime"])
                and int(obj["gob_flags"]) & 0xf00 in (0xa00, 0xb00)
                and int(obj["gob_hitObject"]["gob_flags"]) & 0xf00 == 0x200):
            own = int(obj["gob_hitBox"].dereference()) & 0xffff
            other = int(obj["gob_hitOtherBox"].dereference()) & 0xffff
            if own in (2, 6) or other in (1, 7) or value("gPlayerCollisionResponsePending"):
                attacks[int(obj)] = (active, value("gGameFrameCounter"))
                combat_event("player-attack", obj, own=own, other=other)
        return False

class LifecycleProbe(gdb.Breakpoint):
    def __init__(self, symbol, event):
        super().__init__(symbol)
        self.event = event

    def stop(self):
        obj = gdb.parse_and_eval("object")
        key = int(obj)
        hit = attacks.get(key)
        if hit and hit[0] == active and 0 <= value("gGameFrameCounter") - hit[1] <= 90:
            if self.event == "enemy-rez":
                rez.add(key)
            else:
                if key in rez:
                    removed.add((active, key, hit[1]))
                attacks.pop(key)
                rez.discard(key)
            combat_event(self.event, obj)
        return False

probes = [AttackProbe("DefHit"), LifecycleProbe("RezOutObject", "enemy-rez"),
          LifecycleProbe("GOB_Remove", "enemy-remove")]
for probe in probes:
    probe.silent = True

def snapshot(name):
    address = value("gFramebufferPtr")
    width = value("gGraphicsFramebufferWidth")
    raw = bytes(gdb.selected_inferior().read_memory(address, 1024 * 224 * 2))
    rgb = bytearray()
    for y in range(224):
        for x in range(width):
            pixel = struct.unpack_from(">H", raw, (y * 1024 + x) * 2)[0]
            for shift in (0, 5, 10):
                component = (pixel >> shift) & 31
                rgb.append((component << 3) | (component >> 2))
    (state / (name + ".ppm")).write_bytes(f"P6\n{width} 224\n255\n".encode() + rgb)

with (state / "demos.jsonl").open("w") as trace:
    for stop in range(60000):
        function = gdb.newest_frame().name()
        if function == "MainMenuControllerDraw":
            # Skip only the title's idle wait, not recorded gameplay or transitions.
            gdb.execute("set variable gLevelMapSelectionInitialized = 900")
        elif function == "StartInputPlayback":
            gdb.execute("disable 7")
            attacks.clear()
            rez.clear()
            active = value("gLevelStreamingRetryCount")
            assert active in range(3) and active not in completed, "Unexpected demo recording"
            assert value("gCurrentLevelIndex") == (0, 9, 36)[active], "Unexpected demo level"
            print(f"WII DEMO START {active} level={value('gCurrentLevelIndex')}", flush=True)
        elif function == "gex_present_frame_sized":
            frame = value("gGameFrameCounter") + 1
            key = active, frame
            if key != last_checkpoint:
                record = {"demo": active, "level": value("gCurrentLevelIndex"), "frame": frame}
                if value("gPlayerObject"):
                    raw = bytes(gdb.selected_inferior().read_memory(value("gPlayerObject"), object_type.sizeof))
                    for field in ("gob_xpos", "gob_ypos", "gob_flags", "gob_currentFrameGroup",
                                  "gob_xVel", "gob_yVel", "gob_currentFrameIndex"):
                        record[field] = struct.unpack_from(">I" if field == "gob_flags" else ">i",
                                                           raw, object_fields[field])[0]
                record["buttons"] = value("gInputActionBits")
                record["hp"] = value("gPlayerHitPointCount")
                trace.write(json.dumps(record) + "\n")
                trace.flush()
                if reference and frame >= reference_start[active]:
                    expected = reference.get(key)
                    assert expected is not None, f"Native reference has no checkpoint {key}"
                    differences = {field: (expected[field], record.get(field)) for field in expected
                                   if expected[field] != record.get(field)}
                    assert not differences, f"Demo {key} differs from native: {differences}"
                if frame % 300 == 0:
                    snapshot(f"demo-{active}-{frame:05}")
                print("WII DEMO CHECK " + json.dumps(record), flush=True)
                last_checkpoint = key
        elif function == "M1_ExitLevel":
            playing = value("gInputRecords->playback.playing")
            hp = value("gPlayerHitPointCount")
            print(f"WII DEMO END {active} frame={value('gGameFrameCounter')} playing={playing} hp={hp}", flush=True)
            assert not playing or hp <= 0, "Demo exited while recording and player were still active"
            if reference:
                assert value("gGameFrameCounter") == reference_ends[active], (
                    f"Demo {active} exit differs from native frame {reference_ends[active]}")
            completed.add(active)
            if len(completed) == 3:
                assert removed, "Recorded demos did not verify an attacked enemy's removal"
                pipe = os.open(state / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)
                os.write(pipe, b"PRESS L\n" if os.environ.get("GEX_WII_CONTROLLER") == "nunchuk"
                         else b"PRESS Z\nPRESS START\n")
                os.close(pipe)
                gdb.execute("disable 4 5 6 7")
                for probe in probes:
                    probe.enabled = False
                gdb.execute("continue")
                assert gdb.newest_frame().name() == "exit", "Demo shutdown failed"
                print(f"WII SMOKE PASS: all three attract sequences exercised, {len(removed)} attacked enemies removed, "
                      + ("native checkpoints and exit frames match, " if reference else "") + "shutdown succeeded")
                break
            gdb.execute("enable 7")
        else:
            gdb.execute("bt")
            gdb.execute("info registers")
            raise RuntimeError(f"Unexpected stop in {function}; demo={active}, last checkpoint={last_checkpoint}")
        gdb.execute("continue")
    else:
        raise RuntimeError("Demo stop limit exceeded")
combat.close()
end
