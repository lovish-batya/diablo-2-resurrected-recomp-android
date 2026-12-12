#!/usr/bin/env python3
"""Test the device tools directory assembler and validator. | 测试设备工具目录的组装与校验。"""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zipfile

DEVICE = Path(__file__).resolve().parents[2] / "android" / "device"
sys.path.insert(0, str(DEVICE))
import assemble_tools as tools


def elf(machine=183, align=0x4000, congruent=True):
    """A minimal 64-bit little-endian ELF with one PT_LOAD segment."""
    header = bytearray(64)
    header[:4] = b"\x7fELF"
    header[4], header[5], header[6] = 2, 1, 1
    struct.pack_into("<H", header, 18, machine)
    struct.pack_into("<Q", header, 32, 64)
    struct.pack_into("<HH", header, 54, 56, 1)
    offset, vaddr = 0x4000, 0x4000 if congruent else 0x4100
    segment = struct.pack("<IIQQQQQQ", 1, 5, offset, vaddr, vaddr, 0x100, 0x100, align)
    return bytes(header) + segment + bytes(0x4000 + 0x100 - 64 - 56)


class AssembleToolsTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        root = Path(self.tmp.name)
        self.native, self.runtime, self.spv, self.out = root / "native", root / "runtime", root / "spv", root / "out"
        for d in (self.native, self.runtime / "jniLibs/arm64-v8a", self.runtime / "assets", self.spv):
            d.mkdir(parents=True)
        native = {"libpython_exec.so", "libdmsh_xlate_exec.so", "libspirv_opt_exec.so", "libspirv_val_exec.so", "libdeswizzle.so"}
        for name in native:
            (self.native / name).write_bytes(elf())
        for name in set(tools.REQUIRED_LIBS) - native:
            (self.runtime / "jniLibs/arm64-v8a" / name).write_bytes(elf())
        for name in ("stdlib.zip", "site-packages.zip"):
            with zipfile.ZipFile(self.runtime / "assets" / name, "w") as archive:
                archive.writestr("os.py", b"PATH = '/Users/someone/Lib/os.py'  # end\n")
        (self.runtime / "assets" / "mappings.json").write_bytes(b"{}")
        for name in tools.QUERY_NAMES:
            (self.spv / (name + ".spv")).write_bytes(name.encode())
        (self.spv / "source.sha256").write_text("0" * 64 + "\n")

    def test_complete_inputs_assemble_to_a_valid_directory(self):
        self.assertEqual(tools.assemble(self.out, self.native, self.runtime, self.spv), [])
        self.assertEqual(tools.check(self.out), [])
        self.assertTrue((self.out / "assets/query-spv.zip").is_file())
        self.assertEqual(tools.main(["--check", str(self.out)]), 0)

    def test_build_machine_paths_inside_libraries_are_scrubbed_without_changing_length(self):
        path = b"/Users/someone/work/prefix/lib"
        data = elf() + b"\0" + path + b"\0tail"
        (self.runtime / "jniLibs/arm64-v8a/libssl.so").write_bytes(data)
        self.assertEqual(tools.assemble(self.out, self.native, self.runtime, self.spv), [])
        out = (self.out / "jniLibs/arm64-v8a/libssl.so").read_bytes()
        self.assertEqual(len(out), len(data))
        self.assertNotIn(b"/Users/", out)
        self.assertIn(b"/build" + b"_" * (len(path) - 6) + b"\0tail", out)
        self.assertEqual(tools.scrub_build_paths(b"no paths here"), b"no paths here")
        with zipfile.ZipFile(self.out / "assets/stdlib.zip") as archive:
            content = archive.read("os.py")
        original = b"PATH = '/Users/someone/Lib/os.py'  # end\n"
        self.assertNotIn(b"/Users/", content)
        self.assertEqual(len(content), len(original))
        self.assertTrue(content.startswith(b"PATH = '/build") and content.endswith(b"'  # end\n"))

    def test_misaligned_wrong_machine_and_non_elf_libraries_are_reported(self):
        for name, content in (("libssl.so", elf(align=0x1000)), ("libcrypto.so", elf(machine=62)),
                              ("libcapstone.so", b"junk"), ("libtranslator.so", elf(congruent=False))):
            (self.runtime / "jniLibs/arm64-v8a" / name).write_bytes(content)
        problems = tools.assemble(self.out, self.native, self.runtime, self.spv)
        text = "\n".join(problems)
        self.assertIn("libssl.so: segment 0 alignment 0x1000", text)
        self.assertIn("libcrypto.so: not AArch64", text)
        self.assertIn("libcapstone.so: not an ELF file", text)
        self.assertIn("libtranslator.so: segment 0 offset and address are not congruent", text)

    def test_missing_pieces_and_tampering_are_reported(self):
        (self.runtime / "jniLibs/arm64-v8a/libhactool_exec.so").unlink()
        (self.runtime / "assets/stdlib.zip").unlink()
        problems = "\n".join(tools.assemble(self.out, self.native, self.runtime, self.spv))
        self.assertIn("missing library libhactool_exec.so", problems)
        self.assertIn("missing asset stdlib.zip", problems)
        (self.runtime / "jniLibs/arm64-v8a/libhactool_exec.so").write_bytes(elf())
        with zipfile.ZipFile(self.runtime / "assets/stdlib.zip", "w") as archive:
            archive.writestr("os.py", b"x = 1\n")
        out2 = Path(self.tmp.name) / "out2"
        self.assertEqual(tools.assemble(out2, self.native, self.runtime, self.spv), [])
        (out2 / "assets/stdlib.zip").write_bytes(b"changed")
        self.assertIn("does not match", "\n".join(tools.check(out2)))

    def test_incomplete_query_kernels_and_existing_output_are_refused(self):
        (self.spv / "q_dlt8.spv").unlink()
        with self.assertRaisesRegex(ValueError, "query kernels are missing"):
            tools.assemble(self.out, self.native, self.runtime, self.spv)
        self.out.mkdir(exist_ok=True)
        with self.assertRaisesRegex(ValueError, "already exists"):
            tools.assemble(self.out, self.native, self.runtime, self.spv)


if __name__ == "__main__":
    unittest.main()
