#!/usr/bin/env python3
"""Test the on-device extraction wrapper's machine-readable output. | 测试设备端提取脚本的机器可读输出。"""
import contextlib
import io
import os
from pathlib import Path
import stat
import sys
import tempfile
import unittest
from unittest import mock

DEVICE = Path(__file__).resolve().parents[2] / "android" / "device" / "scripts"
sys.path.insert(0, str(DEVICE))
import device_extract


class DeviceExtractTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.tool = self.root / "hactool"
        self.tool.write_text("#!/bin/sh\n")
        self.tool.chmod(self.tool.stat().st_mode | stat.S_IXUSR)
        self.args = ["--keys", str(self.root / "k"), "--output", str(self.root / "o"),
                     "--workspace", str(self.root / "w"), str(self.root / "a.nsp")]

    def run_main(self, extract=None, tool=True):
        env = {"DM_HACTOOL": str(self.tool)} if tool else {}
        out = io.StringIO()
        with mock.patch.dict(os.environ, env, clear=False), contextlib.redirect_stdout(out):
            if not tool:
                os.environ.pop("DM_HACTOOL", None)
            with mock.patch.object(device_extract.extract_game, "extract", side_effect=extract):
                code = device_extract.main(self.args)
        return code, out.getvalue()

    def test_success_prints_stage_markers_only(self):
        code, out = self.run_main(extract=lambda *a, **k: None)
        self.assertEqual((code, out), (0, "DMSTAGE\textract\nDMSTAGE\textract-done\n"))

    def test_player_facing_errors_keep_their_text(self):
        def fail(*a, **k):
            raise ValueError("No supported update found (requires 1.0.34.0 or 1.0.35.0)")
        code, out = self.run_main(extract=fail)
        self.assertEqual(code, 2)
        self.assertIn("DMERROR\tNo supported update found", out)

    def test_unexpected_errors_never_leak_their_text(self):
        def fail(*a, **k):
            raise OSError("secret=00112233445566778899aabbccddeeff")
        code, out = self.run_main(extract=fail)
        self.assertEqual(code, 1)
        self.assertIn("DMERROR\tExtraction failed (OSError).", out)
        self.assertNotIn("0011", out)

    def test_missing_tool_is_reported_before_any_work(self):
        code, out = self.run_main(extract=lambda *a, **k: self.fail("must not run"), tool=False)
        self.assertEqual(code, 2)
        self.assertIn("DMERROR\tThe extraction tool is missing", out)


if __name__ == "__main__":
    unittest.main()
