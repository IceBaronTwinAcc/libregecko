set pagination off
set confirm off
python
import os
from pathlib import Path
import json
import re
import gdb

inferior = gdb.selected_inferior()
def flush_cpu(value):
    address = int(value.address)
    start = address & ~31
    size = ((address + value.type.sizeof + 31) & ~31) - start
    gdb.execute(f"call ((void (*)(void*, unsigned int))PPCDCacheFlushAsync)((void*){start}, {size})", to_string=True)

gdb.Breakpoint("gex::VideoWindow::create()", internal=True, temporary=True)
gdb.execute("continue", to_string=True)
config = gdb.parse_and_eval("__conf_txt_buffer")
text = bytes(inferior.read_memory(config.address, config.type.sizeof))
standard = os.environ.get("GEX_WII_VIDEO_STANDARD")
if standard:
    # Override only libogc's in-memory settings cache in this isolated test.
    text, count = re.subn(rb"VIDEO=[^\r\n]+", b"VIDEO=" + standard.encode(), text, count=1)
    assert count == 1, "Missing console video standard"
    assert len(text.rstrip(b"\0")) < config.type.sizeof, "Console settings cache overflow"
    inferior.write_memory(config.address, text[:config.type.sizeof].ljust(config.type.sizeof, b"\0"))
else:
    standard = re.search(rb"VIDEO=([^\r\n]+)", text).group(1).decode()

at_movie_start = "GEX_WII_FMV_MOVIE" in os.environ or os.environ.get("GEX_WII_SMOKE_SCENARIO") == "title"
gdb.Breakpoint("GameMain" if at_movie_start else "gex_present_frame_sized", internal=True, temporary=True)
gdb.execute("continue", to_string=True)
assert gdb.newest_frame().name() == ("GameMain" if at_movie_start else "gex_present_frame_sized"), "Video initialization failed"
flush_cpu(gdb.parse_and_eval("'(anonymous namespace)::display'"))
window = gdb.parse_and_eval("'(anonymous namespace)::display'").cast(
    gdb.lookup_type("(anonymous namespace)::WiiVideoWindow").pointer()).dereference()
flush_cpu(window)
mode = window["mode"].dereference()
flush_cpu(mode)
video = {key: int(mode[key]) for key in
         ("fbWidth", "efbHeight", "xfbHeight", "viHeight", "viYOrigin", "viTVMode", "xfbMode")}
video["console_standard"] = standard
# Dolphin's GDB stub exposes RAM, not MMIO; check libogc's flushed register image.
flush_cpu(gdb.parse_and_eval("'video.c'::shdw_regs"))
video["viControl"] = int(gdb.parse_and_eval("('video.c'::shdw_regs)[1]"))
video["viClock"] = int(gdb.parse_and_eval("('video.c'::shdw_regs)[54]"))
assert video["fbWidth"] == 640 and video["efbHeight"] == video["xfbHeight"] == 240, "Expected 640x240 buffers"
assert video["viTVMode"] == {"NTSC": 1, "PAL": 21, "MPAL": 9}[standard], "Incorrect 240p colour standard"
assert video["viHeight"] == 480 and video["xfbMode"] == 0, "Incorrect double-strike layout"
assert not bool(mode["field_rendering"]) and not bool(mode["aa"]), "Field rendering or antialiasing enabled"
assert video["viControl"] & 5 == 5 and not video["viClock"] & 1, "VI is not outputting noninterlaced SD"
(Path(os.environ["GEX_WII_SMOKE_DIR"]) / "video-output.json").write_text(json.dumps(video, indent=2))
print("WII VIDEO: verified 240p VI output " + json.dumps(video), flush=True)
end
