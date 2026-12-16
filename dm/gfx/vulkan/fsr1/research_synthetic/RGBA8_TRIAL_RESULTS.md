# Bounded RGBA8 synthetic trial

## Scope and device

One format was trialed: `VK_FORMAT_R8G8B8A8_UNORM`, against the unchanged
RGBA32F baseline, both on the same Vulkan device, queue and process. Both
shaders come from `sharpen.comp` with only the storage format macro changed;
the rebuilt RGBA32F SPIR-V was byte-identical to the previous baseline.

On Retroid Pocket Flip 2 / Adreno 650 / Vulkan 1.1.128, Vulkan reported
optimal-tiling storage, transfer-source and transfer-destination features and
supported their combined image usage for both formats (format feature flags:
RGBA32F `0x1dd87`, RGBA8 `0xffd83`, required `0xc002`; combined usage result
`VK_SUCCESS`; maximum 2D extent 16384×16384). The display was off before and
after. Standard mode was supplied as context, not independently verified
or changed. No game/app, game data, captures, settings, or other app files
were accessed. Readback was limited to the harness's synthetic output.

## Correctness and fidelity

For 1,986,699 synthetic pixels the RGBA8 GPU result was within one 8-bit
code of a CPU reference that first quantized/dequantized the inputs, applied
the original filter, and quantized the outputs. Only **one channel** differed
from the quantized reference, by one code. The RGBA32F GPU result on the same
quantized input matched its CPU reference within `5.96046e-8`.

The cases included flat colors, single-row/column and image boundaries,
edges, random colors, fractional/zero alpha, 960×540 edges and 1600×900
color/alpha. Small cases used strengths 0, 0.35 and 1; large cases used 0.35.
RGBA8 alpha was byte-exact to its **quantized input**; 846,808 channels of
zero-alpha pixels were byte-exact, including hidden RGB. Across zero-strength
cases, 37,732 RGBA8 channels and corresponding RGBA32F channels matched the
input exactly. This was a defensive shader dispatch, **not** a true host
bypass; an eventual zero setting must skip the pass.

Compared instead with the CPU reference on the **original unquantized
synthetic input**, RGBA8 maximum RGB absolute error was `0.115026`, mean RGB
absolute error `0.000973404`, and maximum alpha error `0.00196081` (numeric
range 0–1). On the same quantized input, maximum RGB difference between
RGBA8 GPU and RGBA32F GPU was `0.00196081`. These are different comparisons:
the latter excludes loss from quantizing the source.

The large worst-case error must not be dismissed as one 8-bit output step.
Quantizing a small nonzero alpha to zero changes which neighbors participate
in the filter's RGB extrema, potentially causing a nonlinear bound change.
An independent artificial three-pixel **CPU-only** check confirmed this
mechanism: alpha `0.001` became zero and center output differed by
`0.0417454243` at strength 0.35. This example does not identify the precise
cause of the GPU trial's single worst pixel. No perceptual or temporal
acceptability is established.

## Timing

Same synthetic inputs were represented in each format, including the same
quantized source values. Each condition used 3 warmup dispatches and 21
individually submitted, fence-waited samples, alternating the order of the
formats across conditions. GPU timestamps bracketed the dispatch from
top-of-pipe to bottom-of-pipe; min/median/nearest-rank p95 are in microseconds.
Uploads, transitions, synchronization barriers, CPU submission/wait and
format conversion are excluded. Both shader formats ran in one process on
the same queue, but clock, scheduling and thermal state were not controlled.
Timestamp valid bits: 48; period: `52.0833 ns`. The code rejected a sample if
the host-observed submission interval could not rule out a full counter wrap.

| Dimensions | Strength | Format | Min µs | Median µs | P95 µs |
|---|---:|---|---:|---:|---:|
| 960×540 | 0.35 | RGBA32F | 2024.635 | 2287.448 | 2296.667 |
| 960×540 | 0.35 | RGBA8 | 2038.490 | 2073.229 | 2075.937 |
| 960×540 | 1.00 | RGBA32F | 2068.646 | 2287.917 | 2292.240 |
| 960×540 | 1.00 | RGBA8 | 2038.698 | 2075.469 | 2077.187 |
| 1600×900 | 0.35 | RGBA32F | 6343.333 | 6361.302 | 6374.531 |
| 1600×900 | 0.35 | RGBA8 | 5719.948 | 5723.698 | 5728.646 |
| 1600×900 | 1.00 | RGBA32F | 6347.708 | 6364.427 | 6382.917 |
| 1600×900 | 1.00 | RGBA8 | 5703.229 | 5739.114 | 5745.989 |

At 1600×900 and strength 0.35, median RGBA8 dispatch was about 10% shorter
than the paired RGBA32F median, but still 5.724 ms. It exceeds an illustrative
1 ms effect budget and is roughly 34% of an entire 16.67 ms/60 Hz frame
budget or 17% of a 33.33 ms/30 Hz frame budget, before any integration costs.
No actual game effect budget was specified, and these intervals do not prove
game frame cost or a gaming gain.

### Actual allocation types

The first compatible memory type was chosen, not an asserted hardware memory
architecture. Both formats' benchmark images used memory type 0, heap 0,
flags `0x1`: device-local, not host-visible/coherent/cached. Upload buffers
used type 4, heap 0, flags `0xf`: device-local, host-visible, host-coherent
and host-cached. Each input and output image allocation was:

| Dimensions | RGBA32F bytes/image | RGBA8 bytes/image |
|---|---:|---:|
| 960×540 | 8,294,400 | 2,073,600 |
| 1600×900 | 23,040,000 | 5,760,000 |

This trial uses normalized straight-alpha numeric RGBA, not sRGB conversion,
HDR, premultiplied alpha, actual game formats, or gameplay. It does not prove
the scene/UI boundary or Vulkan game-format compatibility; no filter is
wired into the game. It does not measure visual/motion quality, sustained
thermal behavior, power, frame rate or CPU cost. Format-conversion passes,
alias/lifetime handling and game synchronization would add unknown cost.

Machine-specific commands are omitted; see README.md for portable build guidance.
