#!/usr/bin/env python3
"""Build a private, ignored development cartridge from the user's retail files."""

import argparse
from pathlib import Path
import struct


ROOT = Path(__file__).resolve().parents[1]
FILES = ("GEX.exe", "IDL/GEX000.IDL", "LEV/GEX001.LEV", "LEV/GEX002.LEV", "LEV/GEX008.LEV")
ROM_BYTES = 0x600000
PROGRAM_OFFSET = 0x2000
FILESYSTEM_OFFSET = 0xB0000
NATIVE4 = bytes((value >> 4) | ((value & 15) << 4) for value in range(256))


def build_filesystem(assets, textures=None):
    files = list(FILES)
    if textures is not None:
        files.append("JAG/TEXTURES.OP")
    result = bytearray(16 + len(files) * 64)
    for i, name in enumerate(files):
        source = textures.resolve() if name == "JAG/TEXTURES.OP" else (assets / name).resolve()
        if name != "JAG/TEXTURES.OP" and not source.is_relative_to(assets.resolve()):
            raise ValueError(f"Asset escapes the supplied installation: {name}")
        data = source.read_bytes()
        result.extend(bytes((-len(result)) % 8192))
        offset = len(result)
        result.extend(data)
        native_offset = 0
        if textures is None and name.endswith((".IDL", ".LEV")) and data:
            result.extend(bytes((-len(result)) % 8192))
            native_offset = len(result)
            result.extend(data.translate(NATIVE4))
        struct.pack_into(">48s4I", result, 16 + i * 64, name.encode("ascii"), offset, len(data),
                         native_offset, len(data) if native_offset else 0)
    struct.pack_into(">8s2I", result, 0, b"LGJFS002", len(files), len(result))
    if len(result) > ROM_BYTES - FILESYSTEM_OFFSET:
        raise ValueError("Selected assets and native texture views exceed the cartridge window")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", required=True, type=Path)
    parser.add_argument("--program", required=True, type=Path, help="Asset-free Gex.bin linked at 0x802000")
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--textures", type=Path, help="Optional private Object Processor texture atlas")
    args = parser.parse_args()
    output = args.output.resolve()
    if not output.is_relative_to(ROOT / "bin/Jaguar"):
        parser.error("Private cartridges must remain under this repository's ignored bin/Jaguar directory")
    program = args.program.read_bytes()
    if len(program) > FILESYSTEM_OFFSET - PROGRAM_OFFSET:
        parser.error("Program overlaps the cartridge filesystem")
    filesystem = build_filesystem(args.assets, args.textures)
    image = bytearray(FILESYSTEM_OFFSET + len(filesystem))
    image[PROGRAM_OFFSET : PROGRAM_OFFSET + len(program)] = program
    image[FILESYSTEM_OFFSET:] = filesystem
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(image)
    print(f"Private development cartridge: {output} ({len(image)} bytes; do not distribute)")


if __name__ == "__main__":
    main()
