import re
import sys
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / "tools"))
from generate_runtime_table import generate_runtime_loader


class RuntimeTableLayout(unittest.TestCase):
    def test_masm_preserves_all_span_and_alias_offsets(self):
        masm = []
        code = generate_runtime_loader(root / "tools/functions.tsv", root, masm)
        offset = 0
        gnu_labels = {}
        for line in code.splitlines():
            if line.strip() == '".balign 4\\n"':
                offset = (offset + 3) & ~3
            elif match := re.fullmatch(r'    GEX_ASM_SYMBOL\((\w+)\) ":\\n"', line):
                gnu_labels[match[1]] = offset
            elif match := re.fullmatch(r'    "\.space (\d+), 0\\n"', line):
                offset += int(match[1])
        gnu_size = offset
        self.assertTrue(gnu_labels)
        offset = 0
        masm_labels = {}
        for line in masm:
            if line == "ALIGN 4":
                offset = (offset + 3) & ~3
            elif match := re.fullmatch(r"(\w+) LABEL BYTE", line):
                masm_labels[match[1]] = offset
            elif match := re.fullmatch(r"BYTE (\d+) DUP \(0\)", line):
                offset += int(match[1])
            else:
                self.assertTrue(line in ("OPTION CASEMAP:NONE", ".data", "END", "") or
                                re.fullmatch(r"PUBLIC \w+", line), line)
        self.assertEqual(masm_labels, gnu_labels)
        self.assertEqual(offset, gnu_size)


if __name__ == "__main__":
    unittest.main()
