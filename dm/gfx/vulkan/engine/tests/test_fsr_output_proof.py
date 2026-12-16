#!/usr/bin/env python3
"""Synthetic CFG tests and validated, independently compiled SPIR-V examples."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument("--glslc", required=True)
parser.add_argument("--spirv-val", required=True)
parser.add_argument("--cxx", default="clang++")
args = parser.parse_args()
source = Path(__file__).with_name("fsr_output_proof_test.cpp")
examples = [
    ("full", "void main(){ color=vec4(0.5); }", True),
    ("both_branches", "void main(){ if(gl_FragCoord.x>1.0) color=vec4(0.5); else color=vec4(1.0); }", True),
    ("partial", "void main(){ if(gl_FragCoord.x>1.0) color=vec4(0.5); }", False),
    ("early_return", "void main(){ if(gl_FragCoord.x>1.0) return; color=vec4(0.5); }", False),
    ("components", "void main(){ color.r=0.1; color.g=0.2; color.b=0.3; color.a=1.0; }", True),
    ("missing_component", "void main(){ color.r=0.1; color.g=0.2; color.b=0.3; }", False),
    ("discard", "void main(){ if(gl_FragCoord.x>1.0) discard; color=vec4(0.5); }", False),
    ("loop", "void main(){ float n=gl_FragCoord.x; while(n>0.0) n-=1.0; color=vec4(n); }", False),
]
with tempfile.TemporaryDirectory(prefix="fsr-output-proof-") as directory:
    root = Path(directory)
    test = root / "proof"
    subprocess.run([args.cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                    str(source), "-o", str(test)], check=True)
    subprocess.run([str(test)], check=True)
    for name, body, expected in examples:
        spv = root / (name + ".spv")
        glsl = "#version 450\nlayout(location=0) out vec4 color;\n" + body + "\n"
        subprocess.run([args.glslc, "-fshader-stage=fragment", "-x", "glsl", "-", "-o", str(spv)],
                       input=glsl, text=True, check=True)
        subprocess.run([args.spirv_val, str(spv)], check=True)
        result = subprocess.run([str(test), str(spv)], check=False).returncode
        if result != (0 if expected else 1):
            raise AssertionError(f"{name}: unexpected proof exit {result}")
        print(f"PASS {name}")
