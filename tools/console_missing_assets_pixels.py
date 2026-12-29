#!/usr/bin/env python3
"""Verify monochrome, centered missing-assets text in a native framebuffer."""

import argparse
from pathlib import Path

from PIL import Image, ImageChops


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--width", type=int, required=True)
    parser.add_argument("--height", type=int, required=True)
    parser.add_argument("--stride", type=int)
    parser.add_argument("--format", choices=("rgba", "yuyv"), required=True)
    args = parser.parse_args()
    stride = args.stride or args.width
    raw = args.capture.read_bytes()
    if args.format == "rgba":
        image = Image.frombytes("RGBA", (stride, args.height), raw).convert("RGB")
        image = image.crop((0, 0, args.width, args.height))
        red, green, blue = image.split()
        assert not ImageChops.difference(red, green).getbbox(), "Framebuffer is not monochrome"
        assert not ImageChops.difference(red, blue).getbbox(), "Framebuffer is not monochrome"
        assert red.getextrema() == (0, 255), "Framebuffer has no white-on-black message"
        cell_width, cell_height = 16, 24
    else:
        assert set(raw[1::2]) == {128}, "Framebuffer is not monochrome"
        assert min(raw[::2]) <= 16 and max(raw[::2]) >= 235, "Framebuffer has no white-on-black message"
        image = Image.frombytes("L", (stride, args.height), raw[::2])
        image = image.point(lambda y: min(255, max(0, (y - 16) * 255 // 219))).convert("RGB")
        image = image.crop((0, 0, args.width, args.height))
        cell_width, cell_height = 8, 16
    image.save(args.capture.with_suffix(".png"))
    bounds = image.getbbox()
    assert bounds, "Message is not visible"
    assert abs((bounds[1] + bounds[3]) / 2 - args.height / 2) <= cell_height / 2 + 2, (
        f"Message is not vertically centered: {bounds}")
    bands = []
    for y in range(args.height):
        ink = image.crop((0, y, args.width, y + 1)).getbbox()
        if not ink:
            continue
        if not bands or bands[-1][1] != y:
            bands.append([y, y + 1])
        else:
            bands[-1][1] += 1
    assert len(bands) == 3, f"Expected three text lines, got {bands}"
    for top, bottom in bands:
        line = image.crop((0, top, args.width, bottom)).getbbox()
        assert abs((line[0] + line[2]) / 2 - args.width / 2) <= cell_width, (
            f"Text line is not horizontally centered: {line}")
    print(f"CENTERED MESSAGE PASS: {args.capture.stem}, {args.width}x{args.height}, bounds={bounds}", flush=True)


if __name__ == "__main__":
    main()
