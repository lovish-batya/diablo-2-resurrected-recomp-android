#!/usr/bin/env python3
"""Test the prebuilt query-kernel path used where glslc is unavailable. | 测试没有 glslc 时用的预编查询核路径。"""
import os
from pathlib import Path
import stat
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

GT = Path(__file__).resolve().parents[2] / "gfx" / "tools"
sys.path.insert(0, str(GT))
import pack_builtin_queries as queries

FAKE_GLSLC = """#!/usr/bin/env python3
import sys
mode = [a for a in sys.argv if a.startswith('-DMODE=')][0].split('=')[1]
out = sys.argv[sys.argv.index('-o') + 1]
open(out, 'wb').write(b'\\x03\\x02\\x23\\x07fake-spirv-mode-' + mode.encode())
"""


class PrebuiltQueryTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.glslc = self.root / "glslc"
        self.glslc.write_text(FAKE_GLSLC)
        self.glslc.chmod(self.glslc.stat().st_mode | stat.S_IXUSR)

    def run_main(self, output, **env):
        with mock.patch.dict(os.environ, env, clear=False), \
                mock.patch.object(sys, "argv", ["pack_builtin_queries.py", "--output", str(output)]):
            queries.main()

    def test_prebuilt_kernels_give_the_same_bundles_as_compiling(self):
        prebuilt = self.root / "prebuilt"
        queries.write_prebuilt(prebuilt, str(self.glslc))
        self.assertEqual((prebuilt / "source.sha256").read_text().strip(), queries.source_sha256())
        compiled, from_prebuilt = self.root / "compiled", self.root / "from-prebuilt"
        self.run_main(compiled, GLSLC=str(self.glslc), DM_QUERY_SPV_DIR="")
        self.run_main(from_prebuilt, GLSLC="/nonexistent/glslc", DM_QUERY_SPV_DIR=str(prebuilt))
        names = sorted(p.name for p in compiled.iterdir())
        self.assertEqual(len(names), 4)
        self.assertEqual(names, sorted(p.name for p in from_prebuilt.iterdir()))
        for name in names:
            self.assertEqual((compiled / name).read_bytes(), (from_prebuilt / name).read_bytes())

    def test_prebuilt_kernels_from_another_source_are_refused(self):
        prebuilt = self.root / "prebuilt"
        queries.write_prebuilt(prebuilt, str(self.glslc))
        (prebuilt / "source.sha256").write_text("0" * 64 + "\n")
        with self.assertRaisesRegex(SystemExit, "different builtin_queries.comp"):
            self.run_main(self.root / "out", DM_QUERY_SPV_DIR=str(prebuilt))
        self.assertFalse((self.root / "out").exists())

    def test_incomplete_or_unrecorded_prebuilt_directory_is_refused(self):
        prebuilt = self.root / "prebuilt"
        queries.write_prebuilt(prebuilt, str(self.glslc))
        (prebuilt / "q_dlt8.spv").unlink()
        with self.assertRaisesRegex(SystemExit, "missing"):
            self.run_main(self.root / "out", DM_QUERY_SPV_DIR=str(prebuilt))
        (prebuilt / "source.sha256").unlink()
        with self.assertRaisesRegex(SystemExit, "no source.sha256"):
            self.run_main(self.root / "out2", DM_QUERY_SPV_DIR=str(prebuilt))

    def test_write_prebuilt_refuses_an_existing_directory(self):
        folder = self.root / "exists"
        folder.mkdir()
        with self.assertRaises(FileExistsError):
            queries.write_prebuilt(folder, str(self.glslc))


if __name__ == "__main__":
    unittest.main()
