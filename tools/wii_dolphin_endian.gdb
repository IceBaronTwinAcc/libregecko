python
import struct
import gdb

def endian_value(expression):
    return int(gdb.parse_and_eval(expression))

def endian_set(expression, value):
    gdb.execute(f"set variable {expression} = {value}", to_string=True)

inferior = gdb.selected_inferior()
scratch = endian_value("(void *)malloc(8192)")
assert scratch, "Endian fixture allocation failed"
inferior.write_memory(scratch, bytes(8192))
cursor = scratch
def allocate(type_name, count=1):
    global cursor
    address = cursor
    cursor += (endian_value(f"sizeof({type_name})") * count + 7) & ~7
    assert cursor <= scratch + 8192, "Endian fixture exceeded its allocation"
    return address

obj = allocate("GXObject")
glob = allocate("Glob")
frame = allocate("GXObFrame")
extra = allocate("GlobExtra")
groups = allocate("void *")
frames = allocate("void *")
extras = allocate("void *", 2)
image = allocate("unsigned char", 53) + 1
gdb.execute(f"set $endian_obj = (GXObject *){obj}", to_string=True)
endian_set("$endian_obj->gob_next", f"(GXObject *){obj}")
endian_set("$endian_obj->gob_prev", f"(GXObject *){obj}")
endian_set("$endian_obj->gob_loadData", f"(void *){glob}")
endian_set("$endian_obj->gob_maxxVel", 1)
endian_set("$endian_obj->gob_field_ptrs[7]", f"(void *){glob}")
endian_set(f"((Glob *){glob})->gxlob_anims", f"(GXObFrame ***){groups}")
inferior.write_memory(groups, struct.pack(">I", frames))
inferior.write_memory(frames, struct.pack(">I", frame))
inferior.write_memory(extras, struct.pack(">II", extra, 0))
endian_set(f"((GXObFrame *){frame})->extras", f"(GlobExtra **){extras}")
endian_set(f"((GlobExtra *){extra})->image", f"(unsigned char *){image}")

saved_mode = endian_value("gLevelHelpBoxDisplayMode")
saved_cursor = endian_value("gTileDrawPacketCursor")
saved_tail = endian_value("gGraphicsGraphicsQueueSpriteDrawPacketsTable")
saved_link = bytes(inferior.read_memory(saved_tail, 4))
saved_page = endian_value("gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag")
saved_camera = {name: endian_value(name) for name in
                ("gLevelM1PlayLevelStateFlag", "gLevelM1PlayLevelStateFlagSlot3", "gRenderCameraOffsetX")}
cache = endian_value("&gGobTextureCacheEntries[998]")
saved_cache = bytes(inferior.read_memory(cache, endian_value("2 * sizeof(ImageCacheEntry)")))
failures = []
try:
    endian_set("gLevelHelpBoxDisplayMode", 4)
    for width, height, expected in ((64, 48, (96, 80)), (127, 31, (159, 63)), (-64, 48, (100, 100))):
        inferior.write_memory(image, struct.pack("<ii", width * 65536, height * 65536))
        gdb.execute("call HelpBoxComputeExtents($endian_obj)", to_string=True)
        actual = endian_value("$endian_obj->gob_work7") & 0xffffffff
        dimensions = (actual & 0xffff, actual >> 16)
        print(f"ENDIAN hint {width}x{height}: {dimensions}, expected {expected}", flush=True)
        if dimensions != expected:
            failures.append(f"Hint extents {width}x{height}: {dimensions} != {expected}")
    gdb.execute("call LST_Remove($endian_obj)", to_string=True)
    endian_set("$endian_obj->gob_xpos", 100 * 65536)
    endian_set("$endian_obj->gob_ypos", 50 * 65536)
    endian_set("$endian_obj->gob_xScale", 65536)
    endian_set("$endian_obj->gob_yScale", 65536)
    endian_set("$endian_obj->gob_angle", 64 * 65536)
    endian_set("$endian_obj->gob_flags2", 0x1000000)
    for name in saved_camera:
        endian_set(name, 0)
    endian_set(f"((GlobExtra *){extra})->color", 0x00123457)
    payload = bytearray(52)
    struct.pack_into("<iiii", payload, 0, 8 * 65536, 6 * 65536, 0, 0)
    payload[16] = 0x42
    struct.pack_into("<H", payload, 18, 998)
    struct.pack_into("<HBBhh", payload, 20, 0x100, 3, 2, 1, 2)
    struct.pack_into("<HBBhh", payload, 28, 0x100, 4, 6, 4, 0)
    inferior.write_memory(image, payload)
    endian_set("gGobTextureCacheEntries[998].id", 0x60200134)
    endian_set("gGobTextureCacheEntries[999].id", 0x70400245)
    packet = endian_value("gTileDrawPacketCursor")
    assert endian_value("gTileDrawArenaEnd") - packet >= 160, "Insufficient contiguous draw arena space"
    gdb.execute("call GOB_DisplayObjectScaleAndRotate($endian_obj)", to_string=True)
    assert endian_value("gTileDrawPacketCursor") == packet + 160, "Expected two rotated sprite segments"
    for index, (page, u, v, width, height) in enumerate(((0x134, 32, 96, 3, 2), (0x245, 64, 112, 4, 6))):
        for copy in range(2):
            data = bytes(inferior.read_memory(packet + index * 80 + copy * 40, 40))
            actual_page = struct.unpack_from(">H", data, 22)[0]
            actual_uv = tuple((data[offset], data[offset + 1]) for offset in (12, 20, 28, 36))
            expected_uv = ((u, v), (u + width - 1, v), (u, v + height - 1),
                           (u + width - 1, v + height - 1))
            print(f"ENDIAN segment {index}, copy {copy}: page={actual_page:#x}, UV={actual_uv}", flush=True)
            if actual_page != page or actual_uv != expected_uv:
                failures.append(f"Rotated segment {index}, copy {copy}: incorrect texture page/UV")
finally:
    if endian_value("$endian_obj->gob_next"):
        gdb.execute("call LST_Remove($endian_obj)", to_string=True)
    endian_set("gLevelHelpBoxDisplayMode", saved_mode)
    endian_set("gTileDrawPacketCursor", f"(int *){saved_cursor}")
    endian_set("gGraphicsGraphicsQueueSpriteDrawPacketsTable", f"(int *){saved_tail}")
    endian_set("gGraphicsGraphicsQueueSpriteDrawPacketsStateFlag", saved_page)
    for name, saved_value in saved_camera.items():
        endian_set(name, saved_value)
    inferior.write_memory(saved_tail, saved_link)
    inferior.write_memory(cache, saved_cache)
    gdb.execute(f"call (void)free((void *){scratch})", to_string=True)
assert not failures, "; ".join(failures)
print("WII ENDIAN PASS: odd-address hint geometry, fallback, two rotated cache segments and both packet copies",
      flush=True)
end
