#!/usr/bin/env python3
"""Compile experimental shaders and run synthetic CPU constant tests, offline."""
import argparse
import hashlib
import pathlib
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
HASHES = {
    "ffx_a.h": "f60e2722fcd13989523b9164d776ab382b3692791767f3bf8bb19967f763f3fb",
    "ffx_fsr1.h": "93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5",
}


def run(*command):
    print("+", *map(str, command), flush=True)
    subprocess.run(command, check=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--ffx-dir", default=ROOT, type=pathlib.Path,
                   help="pinned AMD headers (default: vendored headers)")
    p.add_argument("--glslc", required=True)
    p.add_argument("--spirv-val", required=True)
    p.add_argument("--cxx", default="clang++")
    p.add_argument("--reference-dir", type=pathlib.Path,
                   help="optional prior synthetic prototype directory")
    p.add_argument("--spirv-opt",
                   help="required with --reference-dir to strip debug metadata")
    args = p.parse_args()
    if args.reference_dir and not args.spirv_opt:
        p.error("--reference-dir requires --spirv-opt")
    for name, expected in HASHES.items():
        path = args.ffx_dir / name
        actual = hashlib.sha256(path.read_bytes()).hexdigest()
        if actual != expected:
            raise SystemExit(f"{path}: SHA-256 mismatch; refusing to compile")
        print(f"PASS pinned SHA-256 {name}", flush=True)
    with tempfile.TemporaryDirectory(prefix="fsr1-validate-") as tmp:
        tmp = pathlib.Path(tmp)
        for name in ("easu", "rcas"):
            output = tmp / f"{name}.spv"
            run(args.glslc, "--target-env=vulkan1.1", "-fshader-stage=compute",
                "-I", str(args.ffx_dir), str(ROOT / f"{name}.comp"),
                "-o", str(output))
            run(args.spirv_val, "--target-env", "vulkan1.1", str(output))
            if args.reference_dir:
                reference = tmp / f"{name}-reference.spv"
                run(args.glslc, "--target-env=vulkan1.1", "-fshader-stage=compute",
                    "-I", str(args.ffx_dir),
                    str(args.reference_dir / f"{name}_synthetic.comp"),
                    "-o", str(reference))
                stripped = tmp / f"{name}-stripped.spv"
                reference_stripped = tmp / f"{name}-reference-stripped.spv"
                run(args.spirv_opt, "--strip-debug", str(output), "-o", str(stripped))
                run(args.spirv_opt, "--strip-debug", str(reference), "-o",
                    str(reference_stripped))
                if stripped.read_bytes() != reference_stripped.read_bytes():
                    raise SystemExit(f"{name}: stripped synthetic reference differs")
                print(f"PASS {name} stripped SPIR-V matches synthetic reference",
                      flush=True)
        executable = tmp / "constants_test"
        run(args.cxx, "-std=c++17", "-O1", "-g",
            "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
            "-Wall", "-Wextra", "-Werror", "-pedantic", "-I", str(args.ffx_dir),
            str(ROOT / "constants.cpp"), str(ROOT / "tests/constants_test.cpp"),
            "-o", str(executable))
        run(str(executable))
    print("PASS shader compilation and validation; no GPU execution performed")


if __name__ == "__main__":
    main()
