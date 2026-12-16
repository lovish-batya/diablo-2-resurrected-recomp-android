#!/usr/bin/env python3
"""Build a synthetic-only Android renderer integration executable and fixtures.

The output directory must not exist and must be private. This script builds but
does not run the executable; no device or game inputs are used.

The executable accepts SYNTHETIC_ROOT and one mode per fresh process:
  off             writable SSBO; finish forces slot retirement and writeback
  capture-writer  same draw with synthetic-only capture and input readback
  capture-reader  read-only SSBO plus synthetic-only capture and input readback
  off-order       compute write followed by a dependent fragment atomic
  capture-order   same ordering test with capture and read-preflight disabled
  capture-alias   sampled image aliases the writable guest range; image is skipped
  capture-generation  an image changes generation between two bound views
  capture-io-failure, capture-open-failure, shutdown-armed
The two capture modes require the expected raster output and two correctly
closed four-byte input files. Buffer input dumps are explicitly skipped.
Exit 0 is pass, 1 is regression failure, 2 is setup failure, and 77 means
unsupported GPU features. A fatal renderer abort is also a test failure.
Set XBG_TEST_SYNC_VALIDATION=1 on the test process to require Vulkan
synchronization validation; 77 means the required layer/extensions are absent.
No present is faked: capture.txt intentionally has no END frame record. These
tests neither exercise game resources nor establish a scene-only boundary.
"""
import argparse
import hashlib
import importlib.util
import json
import pathlib
import subprocess
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ENGINE = HERE.parent
GFX = HERE.parents[2]
PACKER = HERE.parents[2] / "tools" / "pack_game_shaders.py"

VERTEX = """#version 450
void main() {
    vec2 p[3] = vec2[](vec2(-1, -1), vec2(3, -1), vec2(-1, 3));
    gl_Position = vec4(p[gl_VertexIndex], 0, 1);
}
"""
FRAGMENT_PREFIX = """#version 450
layout(set=0, binding=0, std430) %sbuffer Scratch { uint value; } scratch;
layout(set=0, binding=1) uniform sampler2D input_image;
layout(set=0, binding=2) uniform sampler2D second_image;
layout(location=0) out vec4 color;
"""
WRITER = (FRAGMENT_PREFIX % "") + """
void main() {
    atomicExchange(scratch.value, 0x51a7b00bu);
    color = vec4(0.25, 0.5, 0.75, 1.0) +
            (texelFetch(input_image, ivec2(0), 0) + texelFetch(second_image, ivec2(0), 0)) * 0.25;
}
"""
READER = (FRAGMENT_PREFIX % "readonly ") + """
void main() {
    color = vec4(0.25, 0.5, 0.75, 1.0) +
            texelFetch(input_image, ivec2(0), 0) * 0.25 +
            texelFetch(second_image, ivec2(0), 0) * 0.25 +
            vec4(float(scratch.value & 1u) * 0.1);
}
"""
WRITER_ORDER = (FRAGMENT_PREFIX % "") + """
void main() {
    uint prior = atomicCompSwap(scratch.value, 0x51a7b00bu, 0x1234abcdu);
    vec4 base = prior == 0x51a7b00bu ? vec4(0.25, 0.5, 0.75, 1.0) : vec4(1.0, 0.0, 0.0, 1.0);
    color = base + (texelFetch(input_image, ivec2(0), 0) +
                    texelFetch(second_image, ivec2(0), 0)) * 0.25;
}
"""
COMPUTE = """#version 450
layout(local_size_x=1) in;
layout(set=0, binding=0, std430) buffer Scratch { uint value; } scratch;
void main() { atomicExchange(scratch.value, 0x51a7b00bu); }
"""

def generate_fixtures(root, glslc, spirv_val):
    """Generate only synthetic controls and XGS bundles in a caller-owned directory."""
    spec = importlib.util.spec_from_file_location("capture_fixture_packer", PACKER)
    packer = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(packer)
    fixtures = (("vertex", "vert", "vs", 0, 0, VERTEX),
                ("writer", "frag", "ps", 4, 1, WRITER),
                ("reader", "frag", "ps", 4, 0, READER),
                ("order", "frag", "ps", 4, 1, WRITER_ORDER),
                ("compute", "comp", "cs", 5, 1, COMPUTE))
    result = []
    for name, shader_stage, pack_stage, stage, write, glsl in fixtures:
        control = (b"synthetic-capture-retirement-" + name.encode()).ljust(0x880, b"\0")
        key = hashlib.sha256(control).hexdigest()[:16]
        control_path = root / (name + ".control")
        control_path.write_bytes(control)
        spv_path = root / (key + ".spv")
        subprocess.run([glslc, "-x", "glsl", "-fshader-stage=" + shader_stage,
                        "--target-env=vulkan1.1", "-o", str(spv_path), "-"],
                       input=glsl.encode(), check=True)
        subprocess.run([spirv_val, "--target-env", "vulkan1.1", str(spv_path)], check=True)
        descriptors = []
        if stage == 4:
            descriptors = [
                {"binding": 0, "type": "storage_buffer", "count": 1,
                 "source": {"category": "resource",
                            "nvn": {"kind": "storage_pointer", "slot": 0}}},
                {"binding": 1, "type": "combined_image_sampler", "count": 1,
                 "source": {"category": "resource",
                            "nvn": {"kind": "texture", "slot": 0, "sampler_slot": 0},
                            "handle_decode": {"type": 0}},
                 "image": {"dim": 1, "arrayed": 0, "multisampled": 0,
                           "depth": 0, "scalar": {"kind": "float"}}},
                {"binding": 2, "type": "combined_image_sampler", "count": 1,
                 "source": {"category": "resource",
                            "nvn": {"kind": "texture", "slot": 1, "sampler_slot": 1},
                            "handle_decode": {"type": 0}},
                 "image": {"dim": 1, "arrayed": 0, "multisampled": 0,
                           "depth": 0, "scalar": {"kind": "float"}}},
            ]
        elif stage == 5:
            descriptors = [{"binding": 0, "type": "storage_buffer", "count": 1,
                            "source": {"category": "resource",
                                       "nvn": {"kind": "storage_pointer", "slot": 0}}}]
        metadata = {"identity": {"key": key}, "stage": pack_stage,
                    "sha256": hashlib.sha256(spv_path.read_bytes()).hexdigest(),
                    "descriptors": descriptors, "capabilities": [1],
                    "interfaces": [], "frozen_job": {}}
        json_path = root / (key + ".vk.json")
        json_path.write_text(json.dumps(metadata), encoding="utf-8")
        packed_key, bundle = packer.pack(json_path)
        assert packed_key == key
        bundle_path = root / (key + ".xgs")
        bundle_path.write_bytes(bundle)
        result.append((name, control_path, bundle_path, key, stage, write))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--glslc", required=True)
    parser.add_argument("--spirv-val", required=True)
    parser.add_argument("--ndk-bin", required=True, type=pathlib.Path)
    parser.add_argument("--engine-build", required=True, type=pathlib.Path)
    parser.add_argument("--output", required=True, type=pathlib.Path)
    parser.add_argument("--android-api", type=int, default=31)
    args = parser.parse_args()
    root = args.output.resolve()
    root.mkdir(mode=0o700)  # Refuse to overwrite any existing directory.
    shader_dir = root / "shaders"
    shader_dir.mkdir(mode=0o700)
    fixtures = generate_fixtures(shader_dir, args.glslc, args.spirv_val)
    target = "--target=aarch64-linux-android" + str(args.android_api)
    with tempfile.TemporaryDirectory(prefix="xbg-harness-build-") as temp:
        objects = []
        for source in (GFX / "nvn" / "nvn_tex.c", GFX / "tex" / "nvn_deswizzle.c"):
            obj = pathlib.Path(temp) / (source.stem + ".o")
            subprocess.run([str(args.ndk_bin / "clang"), target, "-std=gnu17", "-c",
                            str(source), "-o", str(obj)], check=True)
            objects.append(str(obj))
        subprocess.run([str(args.ndk_bin / "clang++"), target, "-std=c++17", "-static-libstdc++",
                        "-I", str(GFX / "nvn" / "include"),
                        str(HERE / "capture_retirement_android.cpp"), *objects,
                        "-Wl,--start-group",
                        str(args.engine_build / "vulkan" / "libdm_vulkan_engine.a"),
                        str(args.engine_build / "spirv-tools" / "libdm_spirv_opt.a"),
                        "-Wl,--end-group", "-lvulkan", "-llog", "-ldl",
                        "-o", str(root / "capture_retirement_android")], check=True)
    (root / "synthetic-capture-retirement.marker").write_text(
        "synthetic-capture-retirement-v1\n", encoding="ascii")
    print("Built real-renderer Android executable and", len(fixtures), "synthetic shaders in", root)
    print("NOT RUN: no GPU, retirement, capture, or regression result has been observed.")


if __name__ == "__main__":
    main()
