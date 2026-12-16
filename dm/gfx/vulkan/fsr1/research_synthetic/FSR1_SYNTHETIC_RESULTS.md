# Full FSR 1: synthetic dynamic-size trial

## Scope and source

This session-only Vulkan experiment calls AMD's official FSR 1 EASU followed
by its official RCAS; it does not edit or link to the game. The original AMD
MIT-licensed headers and their notices are retained unchanged in
`amd-fsr1-a21ffb8/`, pinned to
[`a21ffb8f6c13233ba336352bdff293894c706575`](https://github.com/GPUOpen-Effects/FidelityFX-FSR/tree/a21ffb8f6c13233ba336352bdff293894c706575/ffx-fsr).
`ffx_a.h` SHA-256:
`f60e2722fcd13989523b9164d776ab382b3692791767f3bf8bb19967f763f3fb`;
`ffx_fsr1.h` SHA-256:
`93c3922362ea7fc99cbcc698ca30c98de4f8c246d1fbb0b09e015ddef38ce3a5`.
The original wrappers provide Vulkan image access, clamped samplers and host
constant setup. EASU and RCAS use the official 32-bit implementations; RCAS
denoising is disabled.

The comparison fallback is an **invented synthetic bilinear upscaler**, not
the current game upscaler. No comparison to the game's real output or cost
was made. There is no proof of a scene-only pre-UI boundary, no renderer or
setting integration, and no default change.

## Cases, format and capabilities

In one process, input/output dimensions were changed sequentially:

1. 480×270 → 960×540 (2× per dimension).
2. 800×450 → 1600×900 (2×).
3. 960×540 → 1600×900 (1.667×).

Each case recreated its images at the exact source and destination sizes and
used AMD's `FsrEasuCon` with matching active viewport and physical source
extent. This is a dynamic-size **synthetic model**, not validation of padded
render targets, viewport offsets, aliasing, retained regions, game resolution
transitions or real dynamic-resolution behavior.

All images were `VK_FORMAT_R8G8B8A8_UNORM`, optimal tiled, with sampled,
linear-filter, storage and transfer usage. On Retroid Pocket Flip 2 / Adreno
650 / Vulkan 1.1.128, format features were `0xffd83`, covering required
`0xd003`; combined image usage returned `VK_SUCCESS`, maximum 2D extent
16384×16384. Both wrappers and the synthetic bilinear shader passed
`spirv-val --target-env vulkan1.1`. EASU uses `textureGather` and a
clamp-to-edge sampler; a compute memory barrier separates EASU and RCAS.
Input and output images are distinct.

Only opaque normalized synthetic color is accepted for EASU/RCAS. EASU writes
alpha 1; the host checks opacity before selecting it. RCAS pass-through
preserves alpha but is not alpha-aware: the prior standalone trial observed
hidden zero-alpha RGB affecting an opaque neighbor (10 codes). Transparent
or premultiplied content, HDR and game image formats are unsupported. No
transfer-function conversion is performed; AMD's display-like input
expectations and the actual game's color pipeline remain unverified.

## Behavior and quality

- The synthetic full-off path used the exact same bilinear pipeline and output
  image as its default fallback, with byte-identical results and no FSR
  intermediate allocation or dispatch. This proves only the synthetic
  control path, **not** preservation of the actual game upscaler.
- With FSR enabled and RCAS strength zero, the test used EASU directly,
  allocating no RCAS intermediate and issuing no RCAS dispatch; its output
  was byte-identical to EASU-only. For positive slider `s`, the host maps
  `-log2(s)` stops through AMD's `FsrRcasCon`; slider 1 is maximum RCAS,
  while zero is a host bypass.
- An opaque flat EASU input stayed within two 8-bit codes. The GPU bilinear
  fallback matched a separately calculated CPU bilinear reference within one
  code for all three cases. Opaque output alpha was 255. The synthetic host
  policy rejected nonopaque inputs for FSR. The procedural opaque UI test
  composited a shared bar **after** both results; this is a model, not proof
  that real UI is separate.
- Quality was compared against an analytic procedural RGB scene sampled
  directly at each output resolution. Input images were samples of the same
  invented scene. RGB mean absolute error is in 8-bit codes; PSNR is dB.
  Higher PSNR does not imply better perceived sharpness. These are one
  artificial still scene, not gameplay or temporal evaluation.

| Input → output | Path | RGB MAE | PSNR dB | Max RGB error |
|---|---|---:|---:|---:|
| 480×270 → 960×540 | Bilinear | 0.0795 | 55.009 | 12 |
| 480×270 → 960×540 | EASU | 0.0608 | 58.313 | 12 |
| 480×270 → 960×540 | EASU + RCAS 0.35 | 0.0673 | 57.041 | 14 |
| 480×270 → 960×540 | EASU + RCAS 1 | 0.2880 | 47.841 | 39 |
| 800×450 → 1600×900 | Bilinear | 0.039 | 60.854 | 6 |
| 800×450 → 1600×900 | EASU | 0.039 | 60.958 | 7 |
| 800×450 → 1600×900 | EASU + RCAS 0.35 | 0.043 | 59.556 | 10 |
| 800×450 → 1600×900 | EASU + RCAS 1 | 0.199 | 50.737 | 31 |
| 960×540 → 1600×900 | Bilinear | 0.030 | 62.499 | 6 |
| 960×540 → 1600×900 | EASU | 0.033 | 61.908 | 7 |
| 960×540 → 1600×900 | EASU + RCAS 0.35 | 0.036 | 60.470 | 10 |
| 960×540 → 1600×900 | EASU + RCAS 1 | 0.189 | 51.189 | 32 |

These are synthetic invariants and an analytic-reference comparison, not
an independent CPU implementation of EASU or RCAS, an exhaustive correctness
proof, a visual assessment, or evidence of game UI safety.

## Isolated GPU timing

Each condition used three warmup dispatch groups and 21 individually
submitted/fence-waited groups. A group is either one bilinear dispatch, one
EASU dispatch, or EASU + compute barrier + RCAS. GPU top-to-bottom timestamps
include both FSR passes and their intervening barrier, but exclude image
upload, setup, CPU wait, presentation and other integration costs. The p95 is
the nearest-rank 20th of 21. Conditions ran in fixed order rather than
randomized/interleaved; clock, scheduling and thermal state were not
controlled. Results are not game frame time.

| Input → output | Path | Min µs | Median µs | P95 µs |
|---|---|---:|---:|---:|
| 480×270 → 960×540 | Bilinear | 326.875 | 327.396 | 327.760 |
| 480×270 → 960×540 | EASU | 1031.302 | 1031.510 | 1031.875 |
| 480×270 → 960×540 | EASU + RCAS 0.35 | 3651.250 | 3655.469 | 3658.333 |
| 480×270 → 960×540 | EASU + RCAS 1 | 3647.031 | 3655.469 | 3658.750 |
| 800×450 → 1600×900 | Bilinear | 896.823 | 898.698 | 904.167 |
| 800×450 → 1600×900 | EASU | 2842.552 | 2843.229 | 2849.687 |
| 800×450 → 1600×900 | EASU + RCAS 0.35 | 10302.916 | 10324.375 | 10341.562 |
| 800×450 → 1600×900 | EASU + RCAS 1 | 10304.843 | 10320.989 | 10333.958 |
| 960×540 → 1600×900 | Bilinear | 877.917 | 879.062 | 883.021 |
| 960×540 → 1600×900 | EASU | 2860.156 | 2861.198 | 2862.344 |
| 960×540 → 1600×900 | EASU + RCAS 0.35 | 10305.156 | 10328.906 | 10343.073 |
| 960×540 → 1600×900 | EASU + RCAS 1 | 10315.625 | 10330.416 | 10344.271 |

At 800×450 → 1600×900, EASU + RCAS 0.35 was 10.324 ms median, about 62%
of an entire 16.67 ms/60 Hz frame and 31% of a 33.33 ms/30 Hz frame, before
integration costs. It exceeds an illustrative 1 ms effect budget; no actual
game budget was specified. Do not infer the game's cost or a gaming gain.

The selected queue reported 48 timestamp valid bits and `52.0833 ns` period;
the host rejects samples if its submit-to-fence interval cannot exclude a
full wrap. Image allocations used memory type 0, heap 0, flags `0x1`
(device-local, not host-visible); staging buffers used type 4, heap 0,
flags `0xf` (device-local, host-visible, coherent and cached). At
800×450 → 1600×900, source image allocation was 1,544,192 bytes and each
output/intermediate image allocation was 5,836,800 bytes. Full FSR used a
separate intermediate; the fallback and EASU-only frames did not.

Screen state was reported `OFF` immediately before and after. Standard mode
was supplied as context but could not be independently verified without
accessing vendor settings; it was not changed. No game/app was launched,
and no game data, captures, settings, or other app files were used. Only
artificial output was read back. The four unique remote files and directory
were removed and absence verified.

## Integration blockers

Before any real game implementation: establish the scene-only boundary and
resource ownership for both game versions and real dynamic-resolution
transitions; prove no UI, HUD, subtitles or text enter the pass; verify actual
alpha, transfer/color space, format capabilities, extent/padding and
alias/lifetime/synchronization behavior; preserve the real original upscaler
as the default/fallback and implement a true off path. Separately authorized
target-device evidence must assess motion, visual artifacts, CPU/GPU cost,
frame rate and sustained thermal behavior while honoring the existing
raw-capture restriction. None is established by this synthetic test.

Machine-specific commands are omitted; see README.md for portable build guidance.
