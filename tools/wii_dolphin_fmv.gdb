set pagination off
set confirm off
break gex::ffmpeg_play_video
break abort
break PPCExcptDefaultPanicFn
break exit
continue
python
import os
from pathlib import Path
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
reference = Path(os.environ["GEX_WII_FMV_REFERENCE_DIR"])
movie = int(os.environ["GEX_WII_FMV_MOVIE"])
skip_after = int(os.environ["GEX_WII_FMV_SKIP_AFTER"])
close_after = int(os.environ["GEX_WII_FMV_CLOSE_AFTER"])
control_after = skip_after or close_after
expected_frames = int(os.environ["GEX_WII_FMV_FRAMES"])
inferior = gdb.selected_inferior()
assert "ffmpeg_play_video" in gdb.newest_frame().name(), "Movie decoder was not reached"
path = gdb.parse_and_eval("path")
original = path.string()
replacement = original.replace("GEX000", f"GEX{movie:03}")
assert "GEX000" in original and len(replacement) == len(original), "Unexpected startup movie path"
inferior.write_memory(path, replacement.encode() + b"\0")
completion = int(gdb.parse_and_eval("completion"))
gdb.execute("delete 1")
pipe = os.open(state / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)

class MovieFrames(gdb.Breakpoint):
    def __init__(self):
        super().__init__("(anonymous namespace)::WiiVideoWindow::present_rgb", internal=True)
        self.frames = 0

    def stop(self):
        self.frames += 1
        return self.frames in (1, 2, 30, 60) or self.frames == control_after

frames = MovieFrames()
finished = gdb.FinishBreakpoint(gdb.newest_frame(), internal=True)
compared = 0
audio_verified = False
while True:
    gdb.execute("continue", to_string=True)
    if "ffmpeg_play_video" not in gdb.newest_frame().name() and "present_rgb" not in gdb.newest_frame().name():
        assert finished.return_value is not None, "Movie playback crashed or exited unexpectedly"
        assert int(finished.return_value) == 1, "Movie decoder reported failure"
        break
    assert "present_rgb" in gdb.newest_frame().name(), "Unexpected movie breakpoint"
    frame = gdb.parse_and_eval("frame")
    assert int(frame["width"]) == 320 and int(frame["height"]) == 240, "Incorrect movie geometry"
    if frames.frames in (1, 2, 30):
        raw = bytes(inferior.read_memory(frame["pixels"], int(frame["pitch_bytes"]) * 240))
        rgb = b"".join(raw[y * int(frame["pitch_bytes"]) + x * 4 + 1:
                           y * int(frame["pitch_bytes"]) + x * 4 + 4]
                       for y in range(240) for x in range(320))
        expected = (reference / f"{movie}-{frames.frames}.rgb").read_bytes()
        assert rgb == expected, f"Native/PowerPC movie colour mismatch at frame {frames.frames}"
        (state / f"movie-{movie}-{frames.frames}.rgb").write_bytes(rgb)
        compared += 1
    if frames.frames == 60:
        outer = gdb.newest_frame()
        while "ffmpeg_play_video" not in outer.name():
            outer = outer.older()
        outer.select()
        handle = gdb.parse_and_eval("pcm.handle._M_ptr")
        assert int(handle), "Movie audio output failed to open"
        output = handle.cast(gdb.lookup_type("(anonymous namespace)::WiiPcmOutput").pointer()).dereference()
        samples = bytes(inferior.read_memory(output["buffers"].address, output["buffers"].type.sizeof))
        assert any(samples), "Movie PCM output is silent"
        (state / f"movie-{movie}-audio.pcm").write_bytes(samples)
        audio_verified = True
        gdb.newest_frame().select()
    if frames.frames == control_after:
        command = b"PRESS A\n"
        if close_after:
            command = b"PRESS Z\nPRESS START\n" if os.environ["GEX_WII_CONTROLLER"] == "gamecube" else b"PRESS L\n"
        os.write(pipe, command)
assert int.from_bytes(bytes(inferior.read_memory(completion, 4)), "big") == 1, "Movie completion was not published"
assert compared == 3 and audio_verified, "Movie pixel or audio checks were not exercised"
if control_after:
    assert control_after <= frames.frames < expected_frames, "Controller movie skip/exit failed"
else:
    assert frames.frames == expected_frames, f"Movie ended early: {frames.frames} != {expected_frames}"
assert int(gdb.parse_and_eval("gGameMainLoopState")) == (2 if close_after else 0), "Incorrect movie exit state"
os.close(pipe)
print(f"WII SMOKE PASS: AVI {movie}, {frames.frames} frames, exact native RGB, PCM audio, "
      + ("controller exit" if close_after else "controller skip" if skip_after else "natural completion"), flush=True)
gdb.execute("disconnect")
end
quit
