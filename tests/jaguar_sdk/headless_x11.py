"""Capture and drive only the private Xvfb belonging to a launched emulator."""

import ctypes as C
import os
from pathlib import Path
import re


class XImage(C.Structure):
    _fields_ = [
        ("width", C.c_int), ("height", C.c_int), ("xoffset", C.c_int), ("format", C.c_int),
        ("data", C.c_void_p), ("byte_order", C.c_int), ("bitmap_unit", C.c_int),
        ("bitmap_bit_order", C.c_int), ("bitmap_pad", C.c_int), ("depth", C.c_int),
        ("bytes_per_line", C.c_int), ("bits_per_pixel", C.c_int),
        ("red_mask", C.c_ulong), ("green_mask", C.c_ulong), ("blue_mask", C.c_ulong),
    ]


class PrivateDisplay:
    def __init__(self, process, emulator, state):
        pending = [process.pid]
        environment = None
        while pending:
            proc = Path("/proc") / str(pending.pop())
            try:
                pending.extend(int(pid) for pid in (proc / "task" / proc.name / "children").read_text().split())
                if (proc / "exe").resolve() != emulator:
                    continue
                environment = dict(
                    entry.decode().split("=", 1) for entry in (proc / "environ").read_bytes().split(b"\0")
                    if entry.startswith((b"DISPLAY=", b"XAUTHORITY=", b"SDL_VIDEODRIVER="))
                )
                break
            except (FileNotFoundError, ProcessLookupError):
                continue
        if not environment or environment.get("SDL_VIDEODRIVER") != "x11":
            raise RuntimeError("The launched emulator has no isolated X11 connection")
        display = environment.get("DISPLAY", "")
        authority = Path(environment.get("XAUTHORITY", "")).resolve()
        if not re.fullmatch(r":\d+", display) or authority.parent.parent != (state / "tmp").resolve():
            raise RuntimeError("Refusing to connect outside the emulator's private Xvfb")
        if authority.stat().st_uid != os.getuid():
            raise RuntimeError("The private Xauthority belongs to another user")
        self.x = C.CDLL("libX11.so.6")
        self.xtest = C.CDLL("libXtst.so.6")
        self.open = self.function(self.x, "XOpenDisplay", C.c_void_p, [C.c_char_p])
        self.close_display = self.function(self.x, "XCloseDisplay", C.c_int, [C.c_void_p])
        self.root_window = self.function(self.x, "XDefaultRootWindow", C.c_ulong, [C.c_void_p])
        self.flush = self.function(self.x, "XFlush", C.c_int, [C.c_void_p])
        self.keycode = self.function(self.x, "XKeysymToKeycode", C.c_uint, [C.c_void_p, C.c_ulong])
        self.fake_key = self.function(
            self.xtest, "XTestFakeKeyEvent", C.c_int, [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]
        )
        previous = os.environ.get("XAUTHORITY")
        try:
            os.environ["XAUTHORITY"] = str(authority)
            self.display = self.open(display.encode())
        finally:
            if previous is None:
                os.environ.pop("XAUTHORITY", None)
            else:
                os.environ["XAUTHORITY"] = previous
        if not self.display:
            raise RuntimeError("Cannot open the emulator's private Xvfb")
        self.pressed = set()
        root = C.c_ulong()
        parent = C.c_ulong()
        children = C.POINTER(C.c_ulong)()
        count = C.c_uint()
        query = self.function(self.x, "XQueryTree", C.c_int, [
            C.c_void_p, C.c_ulong, C.POINTER(C.c_ulong), C.POINTER(C.c_ulong),
            C.POINTER(C.POINTER(C.c_ulong)), C.POINTER(C.c_uint),
        ])
        if query(self.display, self.root_window(self.display), C.byref(root), C.byref(parent),
                 C.byref(children), C.byref(count)) and count.value:
            window = children[count.value - 1]
            self.function(self.x, "XMoveResizeWindow", C.c_int, [
                C.c_void_p, C.c_ulong, C.c_int, C.c_int, C.c_uint, C.c_uint,
            ])(self.display, window, 0, 0, 640, 480)
            self.function(self.x, "XSetInputFocus", C.c_int, [
                C.c_void_p, C.c_ulong, C.c_int, C.c_ulong,
            ])(self.display, window, 1, 0)
        if children:
            self.function(self.x, "XFree", C.c_int, [C.c_void_p])(children)
        self.flush(self.display)

    @staticmethod
    def function(library, name, result, arguments):
        function = getattr(library, name)
        function.restype = result
        function.argtypes = arguments
        return function

    def key(self, keysym, pressed):
        code = self.keycode(self.display, keysym)
        if not code or not self.fake_key(self.display, code, pressed, 0):
            raise RuntimeError("Private Xvfb rejected a controller key")
        if pressed:
            self.pressed.add(keysym)
        else:
            self.pressed.discard(keysym)
        self.flush(self.display)

    def capture(self, path):
        dimension = [C.c_void_p, C.c_int]
        width = self.function(self.x, "XDisplayWidth", C.c_int, dimension)(self.display, 0)
        height = self.function(self.x, "XDisplayHeight", C.c_int, dimension)(self.display, 0)
        get_image = self.function(self.x, "XGetImage", C.POINTER(XImage), [
            C.c_void_p, C.c_ulong, C.c_int, C.c_int, C.c_uint, C.c_uint, C.c_ulong, C.c_int,
        ])
        image = get_image(self.display, self.root_window(self.display), 0, 0, width, height, 0xFFFFFFFF, 2)
        if not image:
            raise RuntimeError("Cannot capture the emulator's private display")
        try:
            info = image.contents
            data = C.string_at(info.data, info.bytes_per_line * height)
            pixel_bytes = info.bits_per_pixel // 8
            order = "little" if info.byte_order == 0 else "big"
            rgb = bytearray()
            for y in range(height):
                for x in range(width):
                    offset = y * info.bytes_per_line + x * pixel_bytes
                    pixel = int.from_bytes(data[offset:offset + pixel_bytes], order)
                    for mask in (info.red_mask, info.green_mask, info.blue_mask):
                        rgb.append((pixel & mask) * 255 // mask)
            path.write_bytes(f"P6\n{width} {height}\n255\n".encode() + rgb)
        finally:
            self.function(self.x, "XDestroyImage", C.c_int, [C.POINTER(XImage)])(image)

    def close(self):
        for keysym in list(self.pressed):
            self.key(keysym, False)
        self.close_display(self.display)
