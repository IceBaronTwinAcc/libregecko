#!/usr/bin/env python3
"""Verify private cartridge layout using synthetic, non-retail assets."""

from pathlib import Path
import struct
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import pack_jaguar_demo as packer
import pack_jaguar_textures as textures


class CartridgePacking(unittest.TestCase):
    def setUp(self):
        staging = ROOT / "bin/Jaguar"
        staging.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(prefix="packer-test-", dir=staging)
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)
        self.assets = self.directory / "assets"
        for i, name in enumerate(packer.FILES):
            target = self.assets / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(bytes(range(16 + i)))

    def test_originals_and_native_views_are_disjoint_and_exact(self):
        image = packer.build_filesystem(self.assets)
        magic, count, size = struct.unpack_from(">8s2I", image)
        self.assertEqual((magic, count, size), (b"LGJFS002", len(packer.FILES), len(image)))
        previous = 16 + count * 64
        for i, name in enumerate(packer.FILES):
            path, offset, length, native, native_length = struct.unpack_from(">48s4I", image, 16 + i * 64)
            original = (self.assets / name).read_bytes()
            self.assertEqual(path.rstrip(b"\0").decode(), name)
            self.assertEqual(offset % 8192, 0)
            self.assertGreaterEqual(offset, previous)
            self.assertEqual(image[offset:offset + length], original)
            previous = offset + length
            if name.endswith((".IDL", ".LEV")):
                self.assertEqual(native % 8192, 0)
                self.assertGreaterEqual(native, previous)
                self.assertEqual(native_length, length)
                expected = bytes(((value & 15) << 4) | (value >> 4) for value in original)
                self.assertEqual(image[native:native + native_length], expected)
                previous = native + native_length
            else:
                self.assertEqual((native, native_length), (0, 0))
        self.assertEqual(previous, len(image))

    def test_asset_symlink_cannot_escape_installation(self):
        outside = self.directory / "outside"
        outside.write_bytes(b"synthetic")
        source = self.assets / packer.FILES[0]
        source.unlink()
        source.symlink_to(outside)
        with self.assertRaisesRegex(ValueError, "escapes"):
            packer.build_filesystem(self.assets)

    def test_atlas_replaces_whole_archive_native_mirrors(self):
        capture = self.directory / "capture.bin"
        capture.write_bytes(b"LGJTX001\0\0\x01\x24\0\0\0\0" + bytes(288) + bytes((128, 128, 128, 0)))
        atlas = self.directory / "textures.op"
        atlas.write_bytes(textures.build_atlas([capture]))
        image = packer.build_filesystem(self.assets, atlas)
        self.assertEqual(struct.unpack_from(">I", image, 8)[0], len(packer.FILES) + 1)
        for i in range(len(packer.FILES) + 1):
            name, offset, length, native, native_length = struct.unpack_from(">48s4I", image, 16 + i * 64)
            self.assertEqual((native, native_length), (0, 0))
            if i == len(packer.FILES):
                self.assertEqual(name.rstrip(b"\0"), b"JAG/TEXTURES.OP")
                self.assertEqual(image[offset:offset + length], atlas.read_bytes())
            else:
                self.assertEqual(image[offset:offset + length], (self.assets / packer.FILES[i]).read_bytes())

    def test_native_views_must_also_fit_the_real_cartridge_window(self):
        for name in packer.FILES:
            (self.assets / name).write_bytes(bytes(1024 * 1024))
        with self.assertRaisesRegex(ValueError, "exceed"):
            packer.build_filesystem(self.assets)


if __name__ == "__main__":
    unittest.main()
