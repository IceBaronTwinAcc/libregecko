#!/usr/bin/env python3
"""Verify exact private texture conversion and the native-width atlas reader."""

from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import pack_jaguar_textures as textures

READER = Path(sys.argv.pop(1)).resolve() if len(sys.argv) > 1 else None


def record(opaque=False):
    palette = [0x8000 if opaque else 0, 31, 0x8000, 0x3E0] + [0] * 12
    words = [0x1111] * 128
    words[0], words[2] = 0x3210, 0x1112
    return struct.pack("<144H", *words, *palette) + bytes((128, 128, 128, 0))


class TextureAtlas(unittest.TestCase):
    def setUp(self):
        staging = ROOT / "bin/Jaguar"
        staging.mkdir(parents=True, exist_ok=True)
        self.temporary = tempfile.TemporaryDirectory(prefix="atlas-test-", dir=staging)
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)

    def capture(self, contents):
        path = self.directory / "synthetic.bin"
        path.write_bytes(b"LGJTX001" + struct.pack(">2I", 292, 0) + contents)
        return path

    def test_transparent_and_opaque_black_remain_distinct(self):
        pixels, mask, flags = textures.convert(record())
        self.assertEqual(struct.unpack_from(">4H", pixels), (0, 0xF800, 0, 0x3F))
        self.assertEqual(mask[:2], bytes((0, 0x10)))
        self.assertEqual(flags, 1)
        pixels, mask, flags = textures.convert(record(True))
        self.assertEqual(struct.unpack_from(">4H", pixels), (0, 0xF800, 0, 0x3F))
        self.assertEqual((mask, flags), (b"", 0))

    def test_duplicates_are_removed_and_records_are_hash_sorted(self):
        atlas = textures.build_atlas([self.capture(record() * 2 + record(True))])
        self.assertEqual(struct.unpack_from(">8s2I", atlas), (b"LGJOP004", 2, len(atlas)))
        self.assertLessEqual(struct.unpack_from(">I", atlas, 32)[0], struct.unpack_from(">I", atlas, 64)[0])
        self.assertEqual(struct.unpack_from(">I", atlas, 16)[0], 1)

    def test_raw_only_pages_are_deduplicated_without_converted_views(self):
        capture = self.capture(record())
        raw = self.directory / "raw.bin"
        extra = struct.pack("<128H", *([0x2222] * 128)) + record()[256:]
        raw.write_bytes(b"LGJTX001" + struct.pack(">2I", 292, 0) + record() + extra * 2)
        original = textures.build_atlas([capture])
        atlas = textures.build_atlas([capture], raw_captures=[raw])
        self.assertEqual(len(atlas) - len(original), 256 + 8)
        self.assertEqual(struct.unpack_from(">I", atlas, 8)[0], 1)
        count, index = struct.unpack_from(">2I", atlas, 16)
        self.assertEqual(count, 2)
        pages = []
        for i in range(count):
            fingerprint, offset = struct.unpack_from(">2I", atlas, index + i * 8)
            page = atlas[offset:offset + 256]
            self.assertEqual(fingerprint, textures.page_fingerprint(page))
            pages.append(page)
        self.assertCountEqual(pages, [record()[:256], extra[:256]])
        self.assertEqual(atlas, textures.build_atlas([capture], raw_captures=[raw, raw]))

    def test_truncation_and_reserved_data_are_rejected(self):
        with self.assertRaises(ValueError):
            textures.build_atlas([self.capture(record()[:-1])])
        with self.assertRaises(ValueError):
            textures.build_atlas([self.capture(record()[:-1] + b"\x01")])

    @unittest.skipIf(READER is None, "Pass the native reader executable to verify interoperability")
    def test_native_reader_matches_generated_assets(self):
        path = self.directory / "textures.op"
        capture = self.capture(record() + record(True))
        raw = self.directory / "raw.bin"
        raw.write_bytes(b"LGJTX001" + struct.pack(">2I", 292, 0) +
                        struct.pack("<128H", *([0x2222] * 128)) + record()[256:])
        for banks in (0, 15):
            with self.subTest(palette_banks=banks):
                path.write_bytes(textures.build_atlas([capture], palette_banks=banks, raw_captures=[raw]))
                subprocess.run([READER, path], check=True)


if __name__ == "__main__":
    unittest.main()
