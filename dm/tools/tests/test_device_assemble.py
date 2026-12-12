#!/usr/bin/env python3
"""Test the on-device generation assembly. | 测试设备端的整代组装。"""
from pathlib import Path
import sys
import tempfile
import unittest

DEVICE = Path(__file__).resolve().parents[2] / "android" / "device" / "scripts"
sys.path.insert(0, str(DEVICE))
import device_assemble
import d2rm_private_bundle as bundle


class AssembleTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        self.game, self.pack, self.output = root / "game", root / "pack", root / "out"
        data = self.game / "RomFS" / "data"
        data.mkdir(parents=True)
        (data / ".build.config").write_text("config")
        for name in bundle.PHONE_ARCHIVES:
            (data / name).write_bytes(name.encode())
        (data / "not-needed.data").write_bytes(b"leave me")
        for item in ("out", "shaders", "overlay"):
            (self.pack / item).mkdir(parents=True)
            (self.pack / item / "file").write_text(item)
        (self.pack / "derived.tsv").write_text("derived")
        (self.pack / "pack_info.txt").write_text("PRODUCT=test-1\nTARGET=android\n")
        self.output.mkdir()

    def test_moves_only_the_needed_files_into_the_bundle_layout(self):
        count = device_assemble.assemble(self.game, self.pack, self.output, "test-1")
        self.assertEqual(count, len(bundle.PHONE_ARCHIVES) + 1 + 3 + 2)
        self.assertEqual((self.output / "android/shaders/file").read_text(), "shaders")
        self.assertEqual((self.output / "data/.build.config").read_text(), "config")
        self.assertTrue((self.output / "android/pack_info.txt").is_file())
        self.assertFalse((self.pack / "derived.tsv").exists())          # moved, not copied
        self.assertTrue((self.game / "RomFS/data/not-needed.data").exists())  # unrelated files untouched

    def test_other_product_is_rejected_before_anything_moves(self):
        with self.assertRaisesRegex(ValueError, "does not match"):
            device_assemble.assemble(self.game, self.pack, self.output, "test-2")
        self.assertEqual(list(self.output.iterdir()), [])
        self.assertTrue((self.pack / "derived.tsv").exists())

    def test_missing_pack_item_and_dirty_output_are_rejected(self):
        (self.pack / "shaders" / "file").unlink()
        (self.pack / "shaders").rmdir()
        with self.assertRaisesRegex(ValueError, "missing import item"):
            device_assemble.assemble(self.game, self.pack, self.output, "test-1")
        (self.output / "stray").write_text("x")
        with self.assertRaisesRegex(ValueError, "empty"):
            device_assemble.assemble(self.game, self.pack, self.output, "test-1")


if __name__ == "__main__":
    unittest.main()
