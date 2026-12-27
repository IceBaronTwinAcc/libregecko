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

exec(Path(os.environ["GEX_WII_SDL_AUDIO_HELPER"]).read_text())
# The transition has already stopped music. Use a looping synthetic source
# with unequal gains to test full 16-bit output, not an 8-bit retail sample.
scratch = value("(void *)malloc(4100)")
assert scratch, "Audio fixture allocation failed"
assert value(f"audio_create(gAudioDevice, 4096, 22050, (AudioBuffer **){scratch})") == 0
fixture = int.from_bytes(memory(scratch, 4), "big")
inferior.write_memory(scratch + 4, bytes(range(256)) * 16)
assert value(f"audio_upload((AudioBuffer *){fixture}, 0, (void *){scratch + 4}, 4096, false)") == 0
gdb.execute(f"set variable ((AudioBuffer *){fixture})->left_gain = 227")
gdb.execute(f"set variable ((AudioBuffer *){fixture})->right_gain = 193")
assert value(f"audio_play((AudioBuffer *){fixture}, true)") == 0
dma = gdb.Breakpoint("*__audio_dma_callback")
audio = bytearray()
inputs = bytearray()
queued = bytearray()
class Filled(gdb.FinishBreakpoint):
    def __init__(self, address, length):
        super().__init__(internal=True)
        self.address, self.length = address, length
        self.silent = True

    def stop(self):
        inputs.extend(memory(self.address, self.length))
        return False

class FillProbe(gdb.Breakpoint):
    def stop(self):
        Filled(value("$r4"), value("$r5"))
        return False

class SubmitProbe(gdb.Breakpoint):
    def stop(self):
        queued.extend(memory(value("$r4"), value("$r5")))
        return False

fill = FillProbe("(anonymous namespace)::SdlPcmOutput::fill")
fill.silent = True
submit = SubmitProbe("*AESND_SetVoiceBuffer")
submit.silent = True
buffers = gdb.parse_and_eval("'aesndlib.c'::audio_buffer")
buffer_size = buffers[0].type.sizeof
buffer_address = int(buffers.address)
pcm_buffers = sdl_audio_buffers(gdb.parse_and_eval("gAudioDevice->output._M_ptr"))
missed = 0
for index in range(256):
    gdb.execute("continue", to_string=True)
    stopped_at("__audio_dma_callback")
    current = value("'aesndlib.c'::__aesndcurrab")
    audio.extend(memory(buffer_address + current * buffer_size, buffer_size))
    missed += value("'aesndlib.c'::__aesnddspcomplete") == 0
assert any(sdl_audio_buffers(gdb.parse_and_eval("gAudioDevice->output._M_ptr"))), "SDL mix is silent"
samples = struct.unpack(">" + "h" * (len(audio) // 2), audio)
nonzero = [sample for sample in samples if sample]
metrics = {
    "sdl_dma_buffers": len(pcm_buffers) // 4608,
    "sdl_queue_capacity_ms": len(pcm_buffers) / (4 * 22050) * 1000,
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
expected = bytes(inputs)
for at in range(len(pcm_buffers), len(queued) - 128, 64):
    signature = bytes(queued[at:at + 128])
    if len(set(signature)) < 16:
        continue
    where = expected.find(signature)
    if where >= 0:
        offset = at - where
        begin = max(0, -offset)
        end = min(len(expected), len(queued) - offset)
        assert end - begin > 16384, "Insufficient matched SDL-to-AESND PCM"
        mismatches = sum(expected[i:i + 2] != queued[offset + i:offset + i + 2]
                         for i in range(begin, end, 2))
        metrics["pcm_transport_samples_compared"] = (end - begin) // 2
        metrics["pcm_transport_mismatches"] = mismatches
        break
else:
    raise RuntimeError("AESND submission does not match SDL callback PCM")
(state / "audio-metrics.json").write_text(json.dumps(metrics, indent=2))
assert not mismatches, f"SDL-to-AESND transport inserted or corrupted {mismatches} samples"
print("WII AV: DSP output " + json.dumps(metrics), flush=True)
dma.enabled = fill.enabled = submit.enabled = False
assert value(f"audio_stop((AudioBuffer *){fixture})") == 0
gdb.execute(f"call 'audio_release(AudioBuffer*)'((AudioBuffer *){fixture})", to_string=True)
gdb.execute(f"call (void)free((void *){scratch})", to_string=True)
print("WII SMOKE PASS", flush=True)
gdb.execute("disconnect")
end
quit
