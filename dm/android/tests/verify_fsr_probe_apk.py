#!/usr/bin/env python3
"""Verify FSR and cache testprobe contents in a local APK; never access a device."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import zipfile

p = argparse.ArgumentParser()
p.add_argument("apk", type=Path)
p.add_argument("--glslc", required=True)
p.add_argument("--nm", required=True, help="NDK llvm-nm")
p.add_argument("--fsr-dir", required=True, type=Path)
p.add_argument("--enabled", choices=("yes", "no"), required=True)
p.add_argument("--controls", choices=("yes", "no"), required=True)
args = p.parse_args()
enabled = args.enabled == "yes"
controls = args.controls == "yes"
if controls and not enabled:
    p.error("controls require the opt-in testprobe")

with tempfile.TemporaryDirectory(prefix="dm-fsr-apk-check-") as tmp:
    tmp = Path(tmp)
    shaders = {}
    for name in ("easu", "rcas"):
        output = tmp / (name + ".spv")
        subprocess.run([args.glslc, "--target-env=vulkan1.1", "-O",
                        "-I" + str(args.fsr_dir), str(args.fsr_dir / (name + ".comp")),
                        "-o", str(output)], check=True)
        shaders[name] = output.read_bytes()
    with zipfile.ZipFile(args.apk) as archive:
        lib = archive.read("lib/arm64-v8a/libdm.so")
    library = tmp / "libdm.so"
    library.write_bytes(lib)
    symbols = subprocess.check_output([args.nm, "-D", "--defined-only", str(library)], text=True)
    symbol_names = {line.split()[-1] for line in symbols.splitlines() if line.split()}
    for name in ("dm_fsr_testprobe_set", "dm_fsr_testprobe_get",
                 "dm_fsr_testprobe_set5", "dm_fsr_testprobe_get5"):
        assert (name in symbol_names) == enabled, (name, "symbol presence")
    for name, shader in shaders.items():
        assert (shader in lib) == enabled, (name, "SPIR-V presence")
    for marker in (b"gfx-fsr1-probe", b"gfx-fsr1-strength", b"gfx-vcache-budget"):
        assert (marker in lib) == enabled, (marker, "marker presence")
    for key in (b"fsr_upscale=", b"fsr_sharpness=", b"fsr_sharpness5="):
        assert key in lib, (key, "preserved FSR settings key missing")
print(f"PASS APK inspection: FSR/cache enabled={enabled}; preservation keys present; "
      "settings controls not inspected")
