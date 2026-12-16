#!/usr/bin/env python3
"""Offline-only synthetic checks; does not execute Vulkan or access game data."""
import argparse
import hashlib
import math
import pathlib
import struct
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
PROTOTYPE = ROOT / "prototype_float"
OPTIONS = None


class FloatPrototypeTests(unittest.TestCase):
    def test_shader_build_and_abi(self):
        validator = pathlib.Path(OPTIONS.spirv_val)
        disassembler = validator.with_name("spirv-dis" + validator.suffix)
        for name in ("easu", "rcas"):
            with self.subTest(shader=name), tempfile.TemporaryDirectory() as tmp:
                output = pathlib.Path(tmp) / (name + ".spv")
                subprocess.run([OPTIONS.glslc, "--target-env=vulkan1.1", "-O",
                                "-I", str(ROOT), str(PROTOTYPE / (name + ".comp")),
                                "-o", str(output)], check=True)
                subprocess.run([OPTIONS.spirv_val, "--target-env", "vulkan1.1",
                                str(output)], check=True)
                code = subprocess.check_output([str(disassembler), str(output)], text=True)
                self.assertIn("Rgba16f", code)
                self.assertNotIn("OpCapability StorageImageExtendedFormats", code)

    def test_normalized_packed_float_values_fit_half(self):
        # Every finite, normalized-range source value is exactly representable
        # in half, including packed-format subnormals. This says nothing about
        # the range or transfer curve of an actual game image.
        for fraction_bits in (5, 6):
            for exponent in range(31):
                for fraction in range(1 << fraction_bits):
                    if exponent == 0:
                        x = math.ldexp(float(fraction), 1 - 15 - fraction_bits)
                    else:
                        x = math.ldexp(1.0 + fraction / (1 << fraction_bits),
                                       exponent - 15)
                    if x <= 1:
                        self.assertEqual(struct.unpack("e", struct.pack("e", x))[0], x)
        x = 0.1015625
        self.assertNotEqual(round(x * 255) / 255, x)
        self.assertEqual(struct.unpack("e", struct.pack("e", 1.0))[0], 1.0)

    def test_official_rcas_on_cpu(self):
        header = (ROOT / "ffx_fsr1.h").read_bytes()
        self.assertEqual(hashlib.sha256(header).hexdigest(),
                         "93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5")
        source = header.decode()
        start = source.index(" void FsrRcasF(")
        end = source.index("\n#endif", source.index("  return;}", start))
        function = source[start:end].replace("out AF1 ", "AF1 &")
        harness = (PROTOTYPE / "tests/rcas_cpu_harness.cpp").read_text()
        marker = "// INJECT_AMD_RCAS"
        self.assertEqual(harness.count(marker), 1)
        with tempfile.TemporaryDirectory() as tmp:
            program = pathlib.Path(tmp) / "rcas"
            subprocess.run([OPTIONS.cxx, "-x", "c++", "-std=c++17", "-O1", "-g",
                            "-Wall", "-Wextra", "-Werror", "-Wno-unused-but-set-variable",
                            "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                            "-", "-o", str(program)],
                           input=harness.replace(marker, function), text=True, check=True)
            subprocess.run([str(program)], check=True)

    def test_official_easu_on_cpu(self):
        header = (ROOT / "ffx_fsr1.h").read_bytes()
        self.assertEqual(hashlib.sha256(header).hexdigest(),
                         "93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5")
        source = header.decode()
        start = source.index(" void FsrEasuTapF(")
        end = source.index("\n#endif", source.index("  pix=min(max4", start))
        function = source[start:end]
        for kind in ("AF1", "AF2", "AF3"):
            function = function.replace("inout " + kind + " ", kind + " &")
            function = function.replace("out " + kind + " ", kind + " &")
        start = source.index(" void FsrRcasF(")
        end = source.index("\n#endif", source.index("  return;}", start))
        rcas = source[start:end].replace("out AF1 ", "AF1 &")
        harness = (PROTOTYPE / "tests/easu_cpu_harness.cpp").read_text()
        marker = "// INJECT_AMD_EASU"
        self.assertEqual(harness.count(marker), 1)
        self.assertEqual(harness.count("// INJECT_AMD_RCAS"), 1)
        with tempfile.TemporaryDirectory() as tmp:
            program = pathlib.Path(tmp) / "easu"
            subprocess.run([OPTIONS.cxx, "-x", "c++", "-std=c++17", "-O1", "-g",
                            "-Wall", "-Wextra", "-Werror", "-Wno-unused-but-set-variable",
                            "-fsanitize=address,undefined",
                            "-fno-omit-frame-pointer", "-I", str(ROOT), "-",
                            str(ROOT / "constants.cpp"), "-o", str(program)],
                           input=harness.replace(marker, function).replace("// INJECT_AMD_RCAS", rcas),
                           text=True, check=True)
            subprocess.run([str(program)], check=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--glslc", required=True)
    parser.add_argument("--spirv-val", required=True)
    parser.add_argument("--cxx", default="clang++")
    OPTIONS = parser.parse_args()
    unittest.main(argv=[__file__], verbosity=2)
