# Experimental FSR 1 shader primitives

**Disconnected debug experiment, not an integrated or release-ready feature.**
The game format, transfer function, alpha, image lifetime, dynamic-resolution
viewport and UI composition are unknown. This code proves no scene/UI boundary.
Experimental output may distort UI and loading screens. Do not enable by default
or use these assumptions to decide that an image is safe to process.

## AMD source and license

The adapters call the official FP32 AMD FSR 1 implementation at
[`a21ffb8f6c13233ba336352bdff293894c706575`](https://github.com/GPUOpen-Effects/FidelityFX-FSR/tree/a21ffb8f6c13233ba336352bdff293894c706575).
AMD's FSR source is MIT licensed; `ffx_a.h` also contains a Michal Drobot MIT
notice. Both unmodified upstream headers from `ffx-fsr/` at that commit are
vendored here with all their notices. Retain the notices in any distribution.
Their SHA-256 hashes are:

```
ffx_a.h     f60e2722fcd13989523b9164d776ab382b3692791767f3bf8bb19967f763f3fb
ffx_fsr1.h  93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5
```

Add this directory to the C++ and `glslc` include paths. Do not remove or
modify either source's notices. No game content is needed.

## Vulkan ABI and host obligations

FP32 compute, Vulkan 1.1, 8×8×1 workgroups; dispatch ceil(width/8) by
ceil(height/8). Output bounds checks handle partial workgroups. Formats and
features must be queried and actually enabled on the device; this is not a
claim that the game images meet them.

* **EASU** (`easu.comp`): set 0 binding 1 is a `rgba8` write-only storage image;
  binding 2 is a combined image sampler. Push 64 bytes, four consecutive
  `uvec4`s from `fsr1_experimental::easu_constants`. Sample the full input
  mip level with clamp-to-edge addressing and LOD fixed to that level; input
  must support sampling/texture gather. Use an `R8G8B8A8_UNORM` output view
  with storage-image support. The source viewport must start at (0,0) and
  equal the sampled image-view extent: padding, subrectangles, atlas offsets,
  and retained outside-viewport contents are **not supported**. Each output
  dimension must be between 1× and 2× its corresponding input dimension.
* **RCAS** (`rcas.comp`): set 0 binding 0 is a readonly `rgba8` storage image,
  binding 1 a write-only `rgba8` storage image of the same dimensions. Push a
  4-byte float from `rcas_factor`; call only on `RcasMode::dispatch`. It clamps
  neighbor coordinates to the input extent; mismatched extents cause no writes.
* `rcas_factor(0)` returns `bypass`: **skip RCAS altogether** and use the EASU
  output, without writing or copying through an RCAS shader. Positive strengths
  map to AMD `FsrRcasCon(-log2(strength))`; AMD's zero *stops* means maximum
  sharpening, not bypass. Invalid/nonfinite values must not dispatch.
* Turning full FSR off must bypass both passes and leave the existing upscaler
  and output path unchanged. This host behavior is not implemented here.
* Passes must use distinct, non-overlapping input and output subresources;
  preserve their lifetimes, descriptors and constants until GPU completion.
  Supply correct image layouts, ownership and producer-to-compute,
  EASU-to-RCAS, and compute-to-consumer Vulkan memory barriers. Respect device
  image/dispatch limits, active extents, and format capability bits.

The only tested prototype contract was **opaque**, display-like encoded RGB in
`VK_FORMAT_R8G8B8A8_UNORM` with no color-space conversion, using tightly packed
inputs. EASU forces alpha to 1; RCAS passes alpha but is **not alpha-aware**.
Transparent or premultiplied images, HDR, sRGB views/conversions and other
formats are unsupported. Excluding UI, or preserving its colors and alpha, is
not guaranteed. Filtering through an existing upscale pass can double-filter
and alter output; visual correctness is unverified.

## Offline validation

```
python3 dm/gfx/vulkan/fsr1/tests/validate.py \
  --glslc /path/to/glslc --spirv-val /path/to/spirv-val --cxx clang++
```

The script checks header hashes, compiles both shaders for Vulkan 1.1, validates
SPIR-V, and runs host-side synthetic dimension/strength/bypass tests under
ASan/UBSan. Temporary outputs are deleted. **It does not execute Vulkan** or
test pixels. For a comparison with an existing prior synthetic prototype, add
`--reference-dir /path/to/scene-sharpen-prototype --spirv-opt /path/to/spirv-opt`.
This builds the prior FP32 wrappers with the same compiler and checks that
both stripped SPIR-V binaries are byte-identical. That comparison and earlier
synthetic GPU experiments are not evidence of this integration, rendered game
behavior, UI separation, or real-frame performance.
