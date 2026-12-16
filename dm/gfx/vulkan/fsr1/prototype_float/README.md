# Standalone FP16-intermediate experiment

These shaders are compiled by the experimental Debug testprobe; its renderer
substitution remains fail-closed and they are not used in the release. They
assume opaque, finite RGB already known to be in `[0,1]` and encoded with a
display-like transfer curve.
It does not establish that the game's image meets those requirements, preserve
transparent alpha, tone-map HDR, or solve UI composition. Do not select it
based only on an image format. AMD's unmodified MIT-licensed headers and their
notices remain in the parent directory.

The adapters use FP32 AMD EASU/RCAS arithmetic and RGBA16F storage. EASU writes
alpha one and RCAS passes it through. Half-float storage is not mathematically
lossless for newly computed EASU/RCAS values. The host must check source
sampling, RGBA16F storage and sampling, combined image usage and dimensions,
enabled Vulkan features, active extents, synchronization, lifetimes and all
consumer contracts before any substitution; otherwise use the original
upscaler. The testprobe does not yet establish those contracts.

Run `python3 -B tests/test_float_prototype.py --glslc PATH --spirv-val PATH`
from this directory. The test needs `spirv-dis` alongside `spirv-val` and a
sanitizer-capable C++ compiler. It compiles both adapters and executes synthetic
CPU adaptations of AMD's actual EASU and RCAS functions on synthetic inputs,
including an EASU → FP16 → RCAS chain. It is not a GPU execution and does not
validate game frames.
