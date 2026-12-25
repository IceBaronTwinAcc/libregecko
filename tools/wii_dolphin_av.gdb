set pagination off
set confirm off
set breakpoint pending on
break gex_present_frame_sized
condition 1 gGameFrameCounter >= 90
break graphics_generate_tv_static
break abort
break PPCExcptDefaultPanicFn
break exit
continue
python
import json
import os
from pathlib import Path
import struct
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
inferior = gdb.selected_inferior()

def value(expression):
    return int(gdb.parse_and_eval(expression))

def memory(address, length):
    return bytes(inferior.read_memory(address, length))

def stopped_at(name):
    assert gdb.newest_frame().name() == name, f"Unexpected stop: {gdb.newest_frame().name()}"

pipe = os.open(state / "user/Pipes/Gex", os.O_WRONLY | os.O_NONBLOCK)
held = False
for step in range(900):
    if gdb.newest_frame().name() == "graphics_generate_tv_static":
        break
    stopped_at("gex_present_frame_sized")
    pressed = step % 16 < 8
    if pressed != held:
        os.write(pipe, b"PRESS A\n" if pressed else b"RELEASE A\n")
        held = pressed
    gdb.execute("continue", to_string=True)
else:
    raise RuntimeError("No TV-static transition reached")
if held:
    os.write(pipe, b"RELEASE A\n")
os.close(pipe)
gdb.execute("disable 1 2")
stopped_at("graphics_generate_tv_static")
present = gdb.Breakpoint("gex_present_frame_sized", temporary=True)
gdb.execute("continue", to_string=True)
stopped_at("gex_present_frame_sized")
width = value("width")
assert width == 320, "The AV reference scenario requires 4:3 content"
source = memory(value("pixels"), 1024 * 224 * 2)
(state / "static-rgb555be.bin").write_bytes(source)
window_address = value("display")
window_type = gdb.lookup_type("(anonymous namespace)::WiiVideoWindow").pointer()
gdb.execute("finish", to_string=True)
window = gdb.Value(window_address).cast(window_type).dereference()
mode = window["mode"].dereference()
video = {key: int(mode[key]) for key in
         ("fbWidth", "efbHeight", "xfbHeight", "viHeight", "viYOrigin", "viTVMode", "xfbMode")}
assert not bool(window["display_wide"]), "The AV reference scenario requires a 4:3 display"
assert video["fbWidth"] == 640 and video["efbHeight"] == video["xfbHeight"] == 240, "Expected 640x240 buffers"
assert video["viTVMode"] & 3 == 1 and video["viHeight"] == 480, "Expected 240p double-strike timing"
assert video["xfbMode"] == 0 and not bool(mode["field_rendering"]), "Interlaced field rendering is enabled"
stride = video["fbWidth"] * 2
xfb = memory(window["buffers"][int(window["current"])], stride * video["xfbHeight"])
(state / "static-xfb.yuyv").write_bytes(xfb)
top = (video["xfbHeight"] - 224) // 2
left = (video["fbWidth"] - 640) // 2
errors = 0
for y in range(224):
    a = (top + y) * stride
    for x in range(width):
        pixel = struct.unpack_from(">H", source, (y * 1024 + x) * 2)[0]
        r, g, b = [((pixel >> shift) & 31) for shift in (0, 5, 10)]
        r, g, b = [(c << 3) | (c >> 2) for c in (r, g, b)]
        expected = 16 + ((66 * r + 129 * g + 25 * b + 128) >> 8)
        at = a + (left + x * 2) * 2
        errors += abs(xfb[at] - expected) > 2 or abs(xfb[at + 2] - expected) > 2
assert not errors, f"Static framebuffer-to-XFB coordinate/luma mismatches: {errors}"
assert len(set(xfb[top * stride:(top + 224) * stride:2])) > 4, "Static capture is empty"
borders = xfb[:top * stride] + xfb[(top + 224) * stride:]
assert all(y == 16 for y in borders[::2]), "The eight-row borders are not black"
(state / "video-mode.json").write_text(json.dumps(video, indent=2))
print("WII AV: 240p static matches source at 2x horizontal, 1x vertical GX scaling", flush=True)

dma = gdb.Breakpoint("*audio_dma_callback")
audio = bytearray()
inputs = bytearray()
queued = bytearray()
class Submitted(gdb.FinishBreakpoint):
    def __init__(self, data):
        super().__init__(internal=True)
        self.data = data
        self.silent = True

    def stop(self):
        if int(self.return_value) == 0:
            queued.extend(self.data)
        return False

class SubmitProbe(gdb.Breakpoint):
    def stop(self):
        Submitted(memory(value("$r4"), value("$r5")))
        return False

submit = SubmitProbe("*ASND_AddVoice")
submit.silent = True
buffer_address = value("(unsigned long)&audio_buf")
output_type = gdb.lookup_type("(anonymous namespace)::WiiPcmOutput").pointer()
missed = 0
for index in range(256):
    gdb.execute("continue", to_string=True)
    stopped_at("audio_dma_callback")
    current = value("(unsigned int)curr_audio_buf")
    audio.extend(memory(buffer_address + current * 8192, 4096))
    output = gdb.parse_and_eval("gAudioDevice->output._M_ptr").cast(output_type).dereference()
    inputs.extend(memory(output["buffers"].address, output["buffers"].type.sizeof))
    missed += value("(unsigned int)dsp_complete") == 0
samples = struct.unpack(">" + "h" * (len(audio) // 2), audio)
nonzero = [sample for sample in samples if sample]
metrics = {
    "dma_blocks": 256,
    "dsp_busy_at_dma_callback": missed,
    "nonzero_samples": len(nonzero),
    "distinct_sample_values": len(set(samples)),
    "distinct_low_bytes": len({sample & 255 for sample in nonzero}),
    "peak": max(abs(sample) for sample in samples),
}
(state / "audio-dsp-stereo16be.pcm").write_bytes(audio)
(state / "audio-input-stereo16be.pcm").write_bytes(inputs)
(state / "audio-submitted-stereo16be.pcm").write_bytes(queued)
(state / "audio-metrics.json").write_text(json.dumps(metrics, indent=2))
assert nonzero, "DSP output contains only silence"
assert metrics["distinct_sample_values"] > 256, "DSP output has at most eight-bit amplitude precision"
assert metrics["distinct_low_bytes"] > 16, "DSP output low bytes are unexpectedly quantized"
submitted = struct.unpack(">" + "h" * (len(queued) // 2), queued)
expected = b"".join(struct.pack(">h", sample * 255 // 256) for sample in submitted)
for at in range(3 * 4096, len(audio) - 128, 64):
    signature = bytes(audio[at:at + 128])
    if len(set(signature)) < 16:
        continue
    where = expected.find(signature)
    if where >= 0:
        offset = at - where
        begin = max(0, -offset)
        end = min(len(expected), len(audio) - offset)
        assert end - begin > 16384, "Insufficient matched DSP output"
        mismatches = sum(expected[i:i + 2] != audio[offset + i:offset + i + 2]
                         for i in range(begin, end, 2))
        metrics["waveform_samples_compared"] = (end - begin) // 2
        metrics["waveform_mismatches"] = mismatches
        break
else:
    raise RuntimeError("DSP output does not match submitted 16-bit PCM")
(state / "audio-metrics.json").write_text(json.dumps(metrics, indent=2))
assert not mismatches, f"DSP output inserted or corrupted {mismatches} samples"
print("WII AV: DSP output " + json.dumps(metrics), flush=True)
print("WII SMOKE PASS", flush=True)
gdb.execute("disconnect")
end
quit
