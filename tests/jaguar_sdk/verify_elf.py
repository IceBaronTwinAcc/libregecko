import struct
import sys
from pathlib import Path


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(elf_path, raw_path):
    elf = Path(elf_path).read_bytes()
    raw = Path(raw_path).read_bytes()
    require(elf[:7] == b"\x7fELF\x01\x02\x01", "Expected big-endian ELF32")
    header = struct.unpack_from(">HHIIIIIHHHHHH", elf, 16)
    kind, machine, _, entry, _, shoff, _, _, _, _, shsize, shnum, names_index = header
    require(kind == 2 and machine == 4, "Expected an executable for the 68000")
    require(shsize == 40, "Unexpected ELF32 section header size")
    sections = [struct.unpack_from(">IIIIIIIIII", elf, shoff + i * shsize) for i in range(shnum)]

    def contents(section):
        return elf[section[4] : section[4] + section[5]]

    def string(table, offset):
        return table[offset : table.index(b"\0", offset)].decode("ascii")

    names = contents(sections[names_index])
    named = {string(names, section[0]): section for section in sections}
    symbols = {}
    for section in sections:
        if section[1] != 2:
            continue
        strings = contents(sections[section[6]])
        for offset in range(section[4], section[4] + section[5], section[9]):
            name, value, _, info, _, index = struct.unpack_from(">IIIBBH", elf, offset)
            name = string(strings, name)
            require(not (name and index == 0 and info >> 4 == 1), f"Undefined symbol: {name}")
            symbols[name] = value

    def in_region(name, low, high):
        section = named[name]
        require(section[5] > 0 and low <= section[3] < section[3] + section[5] <= high,
                f"{name} outside expected memory region")
        return section

    in_region(".text", 0x802000, 0xE00000)
    rodata = in_region(".rodata", 0x802000, 0xE00000)
    data = in_region(".data", 0x4000, 0x200000)
    bss = in_region(".bss", 0x4000, 0x200000)
    stacks = in_region(".jaguar.stacks", 0x4000, 0x200000)
    require(entry == symbols["_start"] == 0x802000, "Wrong cartridge payload entry point")
    require(symbols["__stack"] == 0x200000, "Wrong 68000 stack top")
    require(symbols["_end"] + 0x1000 <= symbols["__stack"], "Insufficient 68000 stack space")
    require(stacks[1] == bss[1] == 8, "Stacks and BSS must not occupy cartridge bytes")

    for name in ("libregecko_result", "gpu_result", "dsp_result"):
        require(bss[3] <= symbols[name] < bss[3] + bss[5], f"{name} not in BSS")
    for name, value, width in (("libregecko_data", 3, 4), ("gpu_input", 7, 2), ("dsp_input", 7, 2)):
        offset = symbols[name] - data[3]
        require(0 <= offset <= data[5] - width, f"{name} not in initialized RAM")
        require(int.from_bytes(contents(data)[offset : offset + width], "big") == value,
                f"Wrong initial value for {name}")
    offset = symbols["libregecko_rom_words"] - rodata[3]
    require(contents(rodata)[offset : offset + 16] == struct.pack(">IIII", 7, 14, 21, 28),
            "Read-only fixture data missing from cartridge")

    for core, start, end in (("gpu", 0xF03000, 0xF04000), ("dsp", 0xF1B000, 0xF1D000)):
        image = in_region(f".jaguar.image.{core}_", start, end)
        require(symbols[f"__{core}_image_dest"] == image[3], f"Wrong {core} image destination")
        require(start <= symbols[f"__{core}_entry"] < image[3] + image[5], f"Wrong {core} entry")
        load = symbols[f"__{core}_image_start"]
        require(symbols[f"__{core}_image_end"] - load == image[5], f"Wrong {core} image size")
        offset = load - entry
        require(0 <= offset and raw[offset : offset + image[5]] == contents(image),
                f"{core} image not present at its cartridge load address")

    data_offset = symbols["__data_load"] - entry
    require(data_offset > 0 and raw[data_offset:] == contents(data), "Wrong RAM initialization image")
    require(raw[:named[".text"][5]] == contents(named[".text"]), "Wrong cartridge code image")
    require(0 < len(raw) < 65536, "Smoke payload unexpectedly large")


if __name__ == "__main__":
    verify(*sys.argv[1:])
