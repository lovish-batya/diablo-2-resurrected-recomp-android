# Official FSR 1 RCAS: bounded synthetic comparison

## Source and scope

The trial calls the official AMD FSR 1 **32-bit standalone RCAS** implementation;
it does not run EASU or replace an upscaler. The unmodified public headers
are retained in `amd-fsr1-a21ffb8/`, with their original MIT notices and
attributions, including the additional notice in `ffx_a.h`:

- [AMD FSR 1 `ffx_fsr1.h`](https://github.com/GPUOpen-Effects/FidelityFX-FSR/blob/a21ffb8f6c13233ba336352bdff293894c706575/ffx-fsr/ffx_fsr1.h):
  SHA-256 `93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5`.
- [AMD FSR 1 `ffx_a.h`](https://github.com/GPUOpen-Effects/FidelityFX-FSR/blob/a21ffb8f6c13233ba336352bdff293894c706575/ffx-fsr/ffx_a.h):
  SHA-256 `f60e2722fcd13989523b9164d776ab382b3692791767f3bf8bb19967f763f3fb`.

The original GPU RCAS code is called through `rcas_synthetic.comp`, an
original session-only GLSL wrapper providing clamped storage-image callbacks,
alpha pass-through and push constants. AMD's optional denoising path is not
enabled. `rcas_strength.cpp` calls AMD's official CPU constant setup; its
supported `A_STATIC`/`A_RESTRICT` overrides only adapt the C++ wrapper to the
compilers. Neither official header is modified.

Both RCAS and the previous synthetic filter use RGBA8 UNORM storage images,
32-bit shader arithmetic, identical input bytes, 8×8 workgroups, the same
Vulkan device, queue and process. They use separately allocated images with
the same creation parameters. This is a standalone synthetic experiment,
not game integration or evidence of the game's scene/UI boundary.

## Behavior and safety checks

- Both SPIR-V modules validated for Vulkan 1.1. On Flip 2 / Adreno 650 /
  Vulkan 1.1.128, RGBA8 optimal-tiling storage, transfer-source and
  transfer-destination features were present (`0xffd83`, required `0xc002`);
  the combined image usage returned `VK_SUCCESS`, maximum 2D extent
  16384×16384.
- The test-only host maps a normalized slider `s > 0` to AMD's sharpness
  stops `-log2(s)`, then calls the official `FsrRcasCon`; the resulting
  coefficient was checked for 0.25, 0.35, 0.5 and 1. At zero, the test-only
  host returned the identical input-buffer object and performed no pipeline
  selection or GPU dispatch. AMD's zero **stops** instead means maximum
  sharpening; it is not the host's zero setting. These checks do not prove a
  bypass exists in any game renderer.
- On a 128×72 opaque synthetic input, total absolute RGB code-distance from
  input increased from 18,706 to 37,867 to 81,853 as the slider moved through
  0.25, 0.5 and 1.0. This validates behavior on that input, not perceptual
  equivalence to the other filter's same-numbered settings.
- Opaque flat black, white and midtones at 1×1, 1×19 and 19×1 stayed within
  one 8-bit RGB code. A 3×3 corner exactly matched the corresponding pixel
  in an explicitly clamp-padded 5×5 image. The wrapper clamps edge loads.
  UNORM storage quantizes/clamps output; these checks do not prove HDR,
  arbitrary-float or all-driver behavior.
- AMD's alpha pass-through preserved input alpha bytes in the exercised
  cases, but **does not make the RGB filter alpha-aware**. In a separate
  3×3 synthetic diagnostic, changing RGB behind a zero-alpha neighbor while
  keeping alpha unchanged changed an adjacent opaque output by 10 codes.
  Therefore this trial's host rejects nonopaque input at nonzero strength;
  zero still bypasses without examining or changing it. The diagnostic
  intentionally invoked the shader directly only on artificial pixels.
  Transparent/premultiplied content is **not supported** by this wrapper.

The tests are synthetic invariants, not a separately implemented RCAS CPU
reference, visual-quality judgment, or exhaustive proof of algorithmic
correctness. The input is normalized UNORM with no color-space conversion;
the game's transfer function, alpha, output format, retained image regions
and composition order remain unknown.

## Paired timestamp results

Three warmup dispatches and 21 individually submitted/fence-waited samples
were used per condition. The algorithms were run in alternating AB/BA order
across conditions, not interleaved per sample. GPU timestamps bracketed the
dispatch from top-of-pipe to bottom-of-pipe. Inputs were identical opaque
synthetic bytes in each pair. The p95 is nearest-rank (20th of 21 samples).
Strength values control different algorithms and are **not visually matched**.

| Dimensions | Slider | Algorithm | Min µs | Median µs | P95 µs |
|---|---:|---|---:|---:|---:|
| 960×540 | 0.35 | Existing synthetic filter | 2146.823 | 2218.750 | 2224.167 |
| 960×540 | 0.35 | Official RCAS | 2182.396 | 2190.312 | 2194.792 |
| 960×540 | 1.00 | Existing synthetic filter | 2196.719 | 2217.917 | 2221.042 |
| 960×540 | 1.00 | Official RCAS | 2184.323 | 2193.333 | 2197.396 |
| 1600×900 | 0.35 | Existing synthetic filter | 6146.458 | 6153.646 | 6163.802 |
| 1600×900 | 0.35 | Official RCAS | 6023.073 | 6055.417 | 6064.323 |
| 1600×900 | 1.00 | Existing synthetic filter | 6141.354 | 6149.010 | 6155.937 |
| 1600×900 | 1.00 | Official RCAS | 6076.614 | 6089.271 | 6104.792 |

At 1600×900 and 0.35, RCAS's median was 6.055 ms versus 6.154 ms for the
existing filter, about 1.6% lower in this short run. That is not evidence of
a game performance gain or a robust ordering under uncontrolled clocks and
thermals. The RCAS dispatch alone exceeds an illustrative 1 ms effect budget
and is about 36% of a 16.67 ms 60 Hz frame. No actual game budget was given.

Timestamp valid bits: 48; period: `52.0833 ns`. Samples were rejected if the
host submit-to-fence interval could not rule out a full counter wrap. Timings
exclude image upload, transitions, barriers, format conversion and CPU waits;
marker overhead and scheduling interference may remain. No CPU/frame-rate,
power, thermal, temporal-stability or motion measurement was made.

Both algorithms' benchmark images used memory type 0, heap 0, flags `0x1`
(device-local, not host-visible); staging buffers used type 4, heap 0, flags
`0xf` (device-local, host-visible, coherent and cached). Each input or output
image allocation was 2,073,600 bytes at 960×540 and 5,760,000 bytes at
1600×900. These are isolated synthetic image allocations, not game costs.

The display reported off before and after the run. Standard mode was supplied
as context, not independently verified or changed. No game or app was
launched; no game data, captures, settings, or other app files were used.
The only GPU readback was the test's own synthetic output. Its unique remote
directory and three files were removed and absence verified.

Machine-specific commands are omitted; see README.md for portable build guidance.
