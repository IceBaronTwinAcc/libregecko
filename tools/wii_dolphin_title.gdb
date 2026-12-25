set pagination off
set confirm off
break gex_present_frame_sized
break abort
break PPCExcptDefaultPanicFn
break exit
python
import json
import os
from pathlib import Path
import struct
import gdb

state = Path(os.environ["GEX_WII_SMOKE_DIR"])
inferior = gdb.selected_inferior()
window_type = gdb.lookup_type("(anonymous namespace)::WiiVideoWindow").pointer()
metrics = []
def snapshot_cpu(address, length):
    start = address & ~31
    size = ((address + length + 31) & ~31) - start
    gdb.execute(f"call ((void (*)(void*, unsigned int))PPCDCacheFlushAsync)((void*){start}, {size})", to_string=True)
    return bytes(inferior.read_memory(address, length))

assert gdb.newest_frame().name() == "GameMain", "Missed the framebuffer initialization checkpoint"
window_address = int(gdb.parse_and_eval("'(anonymous namespace)::display'"))
snapshot_cpu(window_address, window_type.target().sizeof)
window = gdb.Value(window_address).cast(window_type).dereference()
for index in range(2):
    # Simulate eviction of stale CPU lines inherited from the heap allocator.
    initial = snapshot_cpu(int(window["buffers"][index]), 640 * 240 * 2)
    (state / f"title-initial-{index}-xfb.yuyv").write_bytes(initial)
    assert initial == b"\x10\x80" * (640 * 240), f"CPU cache eviction corrupted initial XFB {index}"
gdb.execute("continue", to_string=True)

for index in range(120):
    assert gdb.newest_frame().name() == "gex_present_frame_sized", "Title presentation crashed or exited"
    assert int(gdb.parse_and_eval("gCurrentLevelIndex")) == 63, "Left the title screen unexpectedly"
    width = int(gdb.parse_and_eval("width"))
    assert width == 320, "The title reference scenario requires 4:3 content"
    source_address = int(gdb.parse_and_eval("pixels"))
    window_address = int(gdb.parse_and_eval("'(anonymous namespace)::display'"))
    gdb.execute("finish", to_string=True)
    # Observe CPU-owned data through RAM without invalidating either GPU-owned XFB.
    source = snapshot_cpu(source_address, 1024 * 224 * 2)
    snapshot_cpu(window_address, window_type.target().sizeof)
    window = gdb.Value(window_address).cast(window_type).dereference()
    assert not bool(window["display_wide"]), "The title reference scenario requires a 4:3 display"
    current = int(window["current"])
    xfb = bytes(inferior.read_memory(window["buffers"][current], 640 * 240 * 2))
    errors = 0
    examples = []
    for y in range(224):
        for x in range(width):
            pixel = struct.unpack_from(">H", source, (y * 1024 + x) * 2)[0]
            r, g, b = [((pixel >> shift) & 31) for shift in (0, 5, 10)]
            r, g, b = [(c << 3) | (c >> 2) for c in (r, g, b)]
            expected = 16 + ((66 * r + 129 * g + 25 * b + 128) >> 8)
            at = ((y + 8) * 640 + x * 2) * 2
            if abs(xfb[at] - expected) > 2 or abs(xfb[at + 2] - expected) > 2:
                errors += 1
                if len(examples) < 8:
                    examples.append([x, y, expected, xfb[at], xfb[at + 2]])
    borders = xfb[:8 * 640 * 2] + xfb[232 * 640 * 2:]
    border_errors = sum(a != b for a, b in zip(borders, b"\x10\x80" * (len(borders) // 2)))
    metrics.append({"frame": index, "buffer": current, "pixel_errors": errors,
                    "border_errors": border_errors, "examples": examples})
    (state / "title-presentation.json").write_text(json.dumps(metrics, indent=2))
    if index in (0, 119) or errors or border_errors:
        (state / f"title-{index}-rgb555be.bin").write_bytes(source)
        (state / f"title-{index}-xfb.yuyv").write_bytes(xfb)
        (state / f"title-{index}-texture.bin").write_bytes(bytes(inferior.read_memory(window["pixels"], width * 224 * 2)))
    assert not errors, f"Title source-to-XFB mismatches: {metrics[-1]}"
    assert not border_errors, f"Title border flicker: {metrics[-1]}"
    if index != 119:
        gdb.execute("continue", to_string=True)
assert {item["buffer"] for item in metrics} == {0, 1}, "Both display buffers were not exercised"
print("WII SMOKE PASS: 120 title frames, both XFBs, exact source coordinates/luma and black borders", flush=True)
gdb.execute("disconnect")
end
quit
