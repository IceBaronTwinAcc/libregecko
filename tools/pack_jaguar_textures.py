#!/usr/bin/env python3
"""Convert private, observed texture assets into immutable Jaguar Object Processor views."""

import argparse
from collections import Counter
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[1]


def mix(value, word):
    return ((((value << 5) | (value >> 27)) + word) ^ 0x9E3779B9) & 0xFFFFFFFF


def fingerprint(record):
    value = 2166136261
    for word in struct.unpack_from("<144H", record):
        value = mix(value, word)
    return mix(value, int.from_bytes(record[288:291], "big"))


def page_fingerprint(page):
    value = 2166136261
    for word in struct.unpack("<128H", page):
        value = mix(value, word)
    return value


def captured_records(paths):
    for path in paths:
        contents = path.read_bytes()
        if (len(contents) < 16 or contents[:16] != b"LGJTX001\0\0\x01\x24\0\0\0\0" or
                (len(contents) - 16) % 292):
            raise ValueError(f"Invalid captured texture file: {path}")
        for offset in range(16, len(contents), 292):
            record = contents[offset:offset + 292]
            if record[291]:
                raise ValueError("Captured texture reserved byte is nonzero")
            yield record


def convert(record, flip=0):
    if len(record) != 292 or record[291]:
        raise ValueError("Invalid captured texture record")
    words = struct.unpack_from("<128H", record)
    palette = struct.unpack_from("<16H", record, 256)
    gains = record[288:291]
    pixels = bytearray(1024)
    mask = bytearray(256)
    transparent = False
    black = False
    for i in range(512):
        x, y = i % 32, i // 32
        source_index = (15 - y if flip & 2 else y) * 32 + (31 - x if flip & 1 else x)
        source = palette[(words[source_index // 4] >> ((source_index % 4) * 4)) & 15]
        if not source:
            transparent = True
            continue
        red, green, blue = (
            min(((source >> shift) & 31) * gain >> 7, 31)
            for shift, gain in zip((0, 5, 10), gains)
        )
        color = (red << 11) | (blue << 6) | (green << 1) | (green >> 4)
        struct.pack_into(">H", pixels, i * 2, color)
        if not color:
            mask[i // 2] |= 1 << (4 if i % 2 == 0 else 0)
            black = True
    return pixels, mask if black and transparent else b"", int(transparent)


def build_atlas(captures, palette_banks=15, raw_captures=()):
    if not 0 <= palette_banks <= 15:
        raise ValueError("Indexed palette banks must leave bank 15 reserved for black masks")
    frequency = Counter(captured_records(captures))
    records = sorted(frequency, key=lambda record: (fingerprint(record), record))
    if not records or len(records) > 4096:
        raise ValueError("Texture atlas must contain between 1 and 4096 unique views")
    converted = {record: convert(record) for record in records}
    requirements = {}
    candidates = set()
    for record, (pixels, mask, flags) in converted.items():
        colors = set(struct.unpack(">512H", pixels))
        if flags and not mask:
            colors.discard(0)
        requirements[record] = colors
        palette = ((0,) if len(colors) < 16 else ()) + tuple(sorted(colors))
        candidates.add(palette + (0,) * (16 - len(palette)))

    def supported(record, palette):
        return requirements[record] <= set(palette[1:] if converted[record][2] else palette)

    banks = []
    remaining = set(records)
    while candidates and remaining and len(banks) < palette_banks:
        palette = max(sorted(candidates), key=lambda candidate: sum(
            frequency[record] for record in remaining if supported(record, candidate)
        ))
        banks.append(palette)
        remaining.difference_update(record for record in records if supported(record, palette))
        candidates.remove(palette)
    result = bytearray(32 + len(records) * 32)
    result.extend(struct.pack(">256H", *(color for bank in banks for color in bank),
                              *([0] * (256 - len(banks) * 16))))
    pages = {}
    for i, record in enumerate(records):
        pixels, mask, flags = converted[record]
        bank = next((i for i, palette in enumerate(banks) if supported(record, palette)), None)
        source = len(result)
        result.extend(record[:256])
        pages.setdefault(record[:256], source)
        palette = len(result)
        result.extend(record[256:288])
        image = len(result)
        result.extend(pixels)
        black = len(result) if mask else 0
        result.extend(mask)
        views = [(pixels, mask, flags)] + [convert(record, flip) for flip in range(1, 4)]
        for flipped_pixels, flipped_mask, _ in views[1:]:
            result.extend(flipped_pixels)
            result.extend(flipped_mask)
        if bank is not None:
            indices = {color: index for index, color in enumerate(banks[bank]) if index or not flags}
            for view_pixels, view_mask, _ in views:
                indexed = bytearray(256)
                for pixel, color in enumerate(struct.unpack(">512H", view_pixels)):
                    opaque = color or not flags or (view_mask and view_mask[pixel // 2] & (0xF0 >> ((pixel & 1) * 4)))
                    index = indices[color] if opaque else 0
                    indexed[pixel // 2] |= index << (0 if pixel & 1 else 4)
                result.extend(indexed)
        struct.pack_into(">8I", result, 32 + i * 32, fingerprint(record),
                         int.from_bytes(record[288:291], "big"), source, palette, image, black, flags,
                         bank + 1 if bank is not None else 0)
    extra_pages = {record[:256] for record in captured_records(raw_captures)} - pages.keys()
    for page in sorted(extra_pages):
        pages[page] = len(result)
        result.extend(page)
    if len(pages) > 16384:
        raise ValueError("Texture atlas exceeds the raw page index capacity")
    page_index = len(result)
    for page in sorted(pages, key=lambda page: (page_fingerprint(page), page)):
        result.extend(struct.pack(">2I", page_fingerprint(page), pages[page]))
    struct.pack_into(">8s6I", result, 0, b"LGJOP004", len(records), len(result), len(pages), page_index, 0, 0)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--captures", type=Path, required=True)
    parser.add_argument("--raw-captures", type=Path, action="append", default=[],
                        help="Additional capture directory whose raw pages need no converted views")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    output = args.output.resolve()
    if not output.is_relative_to(ROOT / "bin/Jaguar"):
        parser.error("Private texture assets must remain under this repository's ignored bin/Jaguar directory")
    try:
        atlas = build_atlas(sorted(args.captures.glob("libregecko-textures-????.bin")),
                            raw_captures=[path for directory in args.raw_captures
                                          for pattern in ("libregecko-textures-????.bin", "libregecko-rawpages-????.bin")
                                          for path in sorted(directory.glob(pattern))])
    except ValueError as error:
        parser.error(str(error))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(atlas)
    print(f"Private texture atlas: {output} ({len(atlas)} bytes; do not distribute)")


if __name__ == "__main__":
    main()
