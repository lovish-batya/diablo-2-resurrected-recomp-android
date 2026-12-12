#!/usr/bin/env python3
"""Verify exact shader inventory comparisons."""

from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "tools" / "dmsh_vk.py"


class ShaderComparisonTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.reference = Path(self.tmp.name) / "reference"
        self.output = Path(self.tmp.name) / "output"
        self.reference.mkdir()
        self.output.mkdir()

    def compare(self, mode="--compare-exact"):
        return subprocess.run([sys.executable, str(SCRIPT), mode, str(self.reference),
                               str(self.output)], capture_output=True, text=True)

    def test_exact_requires_a_nonempty_matching_inventory(self):
        self.assertNotEqual(self.compare().returncode, 0)
        (self.reference / "shader.xgs").write_bytes(b"synthetic bundle")
        (self.output / "shader.xgs").write_bytes(b"synthetic bundle")
        self.assertEqual(self.compare().returncode, 0)

    def test_exact_rejects_missing_and_extra_bundles(self):
        (self.reference / "shader.xgs").write_bytes(b"synthetic bundle")
        self.assertNotEqual(self.compare().returncode, 0)
        (self.output / "shader.xgs").write_bytes(b"synthetic bundle")
        (self.output / "extra.xgs").write_bytes(b"synthetic bundle")
        self.assertNotEqual(self.compare().returncode, 0)
        self.assertEqual(self.compare("--compare").returncode, 0)

    def test_exact_rejects_different_bundle_contents(self):
        (self.reference / "shader.xgs").write_bytes(bytes(32))
        (self.output / "shader.xgs").write_bytes(b"\x01" + bytes(31))
        self.assertNotEqual(self.compare().returncode, 0)


if __name__ == "__main__":
    unittest.main()
