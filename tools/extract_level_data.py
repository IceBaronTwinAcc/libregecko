"""Extract runtime data from the supported retail executable."""

import argparse
import hashlib
import struct
from pathlib import Path


def extract_strings(image):
    strings = []
    # RT_STRING blocks 1-3, language 0x0409, in the pinned PE's .rsrc section.
    for rva, size in ((0xf2fc0, 0x152), (0xf3114, 0x15e), (0xf3274, 0x624)):
        offset = 0x61c00 + rva - 0xa7000
        end = offset + size
        for _ in range(16):
            units, = struct.unpack_from("<H", image, offset)
            offset += 2
            text = image[offset:offset + 2 * units].decode("utf-16le")
            strings.append(text.encode("ascii") + b"\0")
            offset += 2 * units
        if offset != end:
            raise ValueError(f"invalid string resource size at RVA {rva:#x}")
    return b"".join(strings)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    tables = parser.add_mutually_exclusive_group()
    tables.add_argument("--demo-sequence", action="store_true")
    tables.add_argument("--sound-sizes", action="store_true")
    tables.add_argument("--object-definitions", action="store_true")
    tables.add_argument("--tile-attributes", action="store_true")
    tables.add_argument("--script-tables", action="store_true")
    tables.add_argument("--script-routines", action="store_true")
    tables.add_argument("--corner-motion", action="store_true")
    tables.add_argument("--player-motion", action="store_true")
    tables.add_argument("--object-runtime", action="store_true")
    tables.add_argument("--collision-effects", action="store_true")
    tables.add_argument("--object-effects", action="store_true")
    tables.add_argument("--object-palettes", action="store_true")
    tables.add_argument("--voice-situations", action="store_true")
    tables.add_argument("--level-selector", action="store_true")
    tables.add_argument("--menu-graphics", action="store_true")
    tables.add_argument("--title-data", action="store_true")
    tables.add_argument("--player-effects", action="store_true")
    tables.add_argument("--hub-tv", action="store_true")
    tables.add_argument("--results-ui", action="store_true")
    tables.add_argument("--encounter-motion", action="store_true")
    tables.add_argument("--player-states", action="store_true")
    tables.add_argument("--state-names", action="store_true")
    tables.add_argument("--strings", action="store_true")
    args = parser.parse_args()
    try:
        image = args.executable.read_bytes()
        if hashlib.sha256(image).hexdigest() != (
            "e1fd63ecb09fca29d63286e22447752dcb120d7e682f8759d1021776f7698b86"
        ):
            parser.error("executable is not the supported retail revision")
        if args.strings:
            strings = extract_strings(image)
            with args.output.open("xb") as output:
                output.write(strings)
            return
        # The pinned PE's .data section starts at VA 0x451000 / file offset 0x4f000.
        def data_span(start, end):
            offset = 0x4f000 + start - 0x451000
            return image[offset:offset + (end - start)]

        if args.collision_effects:
            # Only selector bytes, not the x86 jump addresses that precede them.
            with args.output.open("xb") as output:
                for start, count in ((0x417284, 178), (0x41735c, 177), (0x41742c, 177)):
                    offset = 0x400 + start - 0x401000
                    output.write(image[offset:offset + count])
                output.write(data_span(0x456888, 0x456af0))
                output.write(data_span(0x457ee0, 0x457ee8))
            return

        spans = ()
        if args.script_tables:
            spans = ((0x458cd0, 0x458e28), (0x45f00c, 0x45f078), (0x45b808, 0x45b96c))
        elif args.script_routines:
            spans = ((0x458c90, 0x458cd0),)
        elif args.player_motion:
            spans = ((0x4586a8, 0x458a60), (0x45a6d8, 0x45a6e0), (0x45a710, 0x45aad8), (0x45aaec, 0x45ab68))
        elif args.object_runtime:
            spans = ((0x458e28, 0x458ed4), (0x458edc, 0x458ee0), (0x458f14, 0x458f78),
                     (0x458fe8, 0x459118), (0x4592b0, 0x4593b8), (0x45b068, 0x45b098),
                     (0x45b0b0, 0x45b0d8))
        elif args.object_effects:
            spans = ((0x453510, 0x454f50), (0x455e5c, 0x455eac), (0x45b268, 0x45b570),
                     (0x45b5e8, 0x45b5f0), (0x45b628, 0x45b808), (0x45c960, 0x45c990),
                     (0x45fb10, 0x45fe30))
        elif args.object_palettes:
            spans = ((0x45b154, 0x45b268),)
        elif args.menu_graphics:
            spans = ((0x4517f0, 0x45350c), (0x460258, 0x460710))
        elif args.title_data:
            spans = ((0x455f64, 0x4560e8), (0x4561c8, 0x456208), (0x45aba8, 0x45acc0))
        elif args.player_effects:
            spans = ((0x458a60, 0x458c78), (0x45a6f8, 0x45a710), (0x459118, 0x4592b0))
        elif args.hub_tv:
            spans = ((0x45acc8, 0x45add0), (0x45adf8, 0x45ae78), (0x45aed4, 0x45af24))
        elif args.results_ui:
            spans = ((0x4560f0, 0x4561c8), (0x456208, 0x4562a8))
        elif args.encounter_motion:
            spans = ((0x45c990, 0x45ca38), (0x45f200, 0x45fb0c), (0x45ff10, 0x460028))
        elif args.state_names:
            spans = ((0x4563b0, 0x456888), (0x457648, 0x4577b0), (0x45aad8, 0x45aaec))
        if spans:
            with args.output.open("xb") as output:
                for start, end in spans:
                    output.write(data_span(start, end))
            return
        if args.demo_sequence:
            start, end = 0x455c67, 0x455cae
        elif args.sound_sizes:
            start, end = 0x451048, 0x4514ac
        elif args.object_definitions:
            start, end = 0x45ca38, 0x45efd0
        elif args.tile_attributes:
            start, end = 0x45b9a0, 0x45c960
        elif args.corner_motion:
            start, end = 0x457ee8, 0x4586a8
        elif args.voice_situations:
            start, end = 0x4598b8, 0x45a10c
        elif args.level_selector:
            start, end = 0x45a1d4, 0x45a5c4
        elif args.player_states:
            start, end = 0x456b08, 0x457648
        else:
            start, end = 0x4577b0, 0x457c38
        with args.output.open("xb") as output:
            output.write(data_span(start, end))
    except (OSError, ValueError, struct.error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
