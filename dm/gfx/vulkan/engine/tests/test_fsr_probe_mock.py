#!/usr/bin/env python3
"""Compile and run the real FSR host backend against synthetic Vulkan calls."""
import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("--ndk", required=True)
parser.add_argument("--glslc", required=True)
parser.add_argument("--cxx", default="clang++")
args = parser.parse_args()

engine = Path(__file__).resolve().parents[1]
fsr = engine.parent / "fsr1"
headers = list(Path(args.ndk).glob("toolchains/llvm/prebuilt/*/sysroot/usr/include/vulkan/vulkan.h"))
if len(headers) != 1:
    parser.error("expected one Android NDK Vulkan header set")
include = headers[0].parent.parent
with tempfile.TemporaryDirectory(prefix="fsr-probe-mock-") as directory:
    root = Path(directory)
    shutil.copytree(include / "vulkan", root / "vulkan")
    shutil.copytree(include / "vk_video", root / "vk_video")
    subprocess.run([sys.executable, "-B", str(engine / "gen_fsr_spv.py"), args.glslc,
                    str(fsr), str(root / "xbg_fsr_spv.h")], check=True)
    executable = root / "probe"
    subprocess.run([args.cxx, "-std=c++17", "-O1", "-g", "-Wall", "-Wextra",
                    "-Werror", "-Wno-missing-field-initializers", "-fsanitize=address,undefined",
                    "-fno-omit-frame-pointer", "-I", str(root), "-I", str(engine),
                    str(engine / "xbg_fsr_probe.cpp"), str(fsr / "constants.cpp"),
                    str(engine / "tests/fsr_probe_mock_test.cpp"), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)
print("PASS FSR backend format, allocation, barrier and lifetime mocks (not GPU execution)")
