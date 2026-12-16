# Official FSR1 packed FP16: same-mode synthetic comparison

## Device mode and restoration

The user manually selected High Performance via the vendor tile. At the
start, `settings get system performance_mode` read `2` and the screen was
on. The display was put to sleep as authorized; mode then read `2` and both
display states read `OFF` immediately before and immediately after the
benchmark. **Effective High performance was user-confirmed, not independently
verified** by a vendor policy signal. Earlier Standard-mode results were not
used in the same-mode comparison.

Afterward, `settings put system performance_mode 0` succeeded, readback was
`0`, and both display states remained `OFF`. **Effective vendor Standard
restoration could not be independently verified**: the command establishes
the setting readback, not that vendor-side effects match a tile selection.
Please verify the Performance tile if confirmation of effective Standard is
required. All six uniquely named remote test files and their directory were
removed; absence was verified. No game or app was launched, and no game data,
captures, or other app files were used.

## Feature enablement and shader provenance

Adreno 650, Vulkan 1.1.128 reported `VK_KHR_shader_float16_int8`,
`shaderFloat16=1`, and `shaderInt16=1`. For the actual comparison, the
standalone Vulkan device **enabled** the extension, `shaderFloat16=1` and
`shaderInt16=1`; it did not enable `shaderInt8` or any 16-bit storage feature.
The earlier capability probe reported `storageBuffer16BitAccess=1` but
`uniformAndStorageBuffer16BitAccess=0`, `storagePushConstant16=0` and
`storageInputOutput16=0`; this trial uses 32-bit push constants and RGBA8
images rather than 16-bit interface storage.

Both packed modules compile and validate for Vulkan 1.1; SPIR-V declares
`Float16` and `Int16`. EASU uses AMD's official `FsrEasuH` packed-tap path;
RCAS uses official `FsrRcasHx2` processing two 8×8 tiles per workgroup.
Consequently this compares complete implementations, including different
RCAS work distribution, not arithmetic precision alone. The unmodified
official MIT headers and their AMD/Michal Drobot notices remain in
`amd-fsr1-a21ffb8/` at commit
`a21ffb8f6c13233ba336352bdff293894c706575`; hashes and public source links
are in `RCAS_TRIAL_RESULTS.md`. The packed SPIR-V hashes are:

- EASU `045c7dee8e20b42671669f8dc5b5b850b82119f601910c2a3b2cd55c08a4fac3`
- RCAS `bc92ee89f5c5aa13c0db6397eadfa54fe7b94a31008a738256c44f3de483d69d`

Both paths use the same synthetic opaque RGBA8 UNORM images, source bytes,
output dimensions, resources and queue. Vulkan reported format features
`0xffd83`, covering required `0xd003`, and success for combined
sampled/linear/storage/transfer usage. No EASU/RCAS color conversion is
performed. Transparent, premultiplied and HDR inputs are unsupported; the
synthetic host rejects nonopaque FSR input before recording dispatches.

## Correctness and precision

Opaque flat inputs passed within two 8-bit codes for FP32 and FP16, both
EASU alone and EASU + RCAS. Alpha remained 255 in the tested outputs. Both
paths rejected a nonopaque synthetic input. RCAS zero bypassed the RCAS pass
and produced exactly the EASU-only bytes; no RCAS intermediate was used.
The odd 957×537 output exercises partial packed tiles and boundaries.

FP16 vs FP32 differences are 8-bit RGB output codes, not an independent
proof that either path is correct:

| Input → output | Path | Mean absolute | Max | Border max | Channels >4 |
|---|---|---:|---:|---:|---:|
| 479×269 → 957×537 | EASU | 0.0278 | 6 | 1 | 1 |
| 479×269 → 957×537 | EASU + RCAS 0.35 | 0.0361 | 8 | 2 | 2 |
| 479×269 → 957×537 | EASU + RCAS 1 | 0.1813 | 23 | 4 | 715 |
| 800×450 → 1600×900 | EASU | 0.0139 | 3 | 1 | 0 |
| 800×450 → 1600×900 | EASU + RCAS 0.35 | 0.0183 | 4 | 2 | 0 |
| 800×450 → 1600×900 | EASU + RCAS 1 | 0.1265 | 10 | 4 | 942 |
| 960×540 → 1600×900 | EASU | 0.0142 | 4 | 1 | 0 |
| 960×540 → 1600×900 | EASU + RCAS 0.35 | 0.0188 | 6 | 2 | 2 |
| 960×540 → 1600×900 | EASU + RCAS 1 | 0.1319 | 16 | 4 | 1,231 |

For the single analytic synthetic scene at 800×450 → 1600×900 and
strength 0.35, RGB PSNR against the output-resolution procedural reference
was 59.556 dB for FP32 and 58.753 dB for FP16. This is not a perceptual
evaluation; the high-strength outliers and temporal behavior need further
investigation before any adoption. UNORM output also cannot reveal all
possible intermediate NaNs. No UI, game format, transfer function,
scene-boundary or transition safety is established.

## Interleaved GPU timestamps

For each condition, three warmups per precision and 21 samples per precision
were issued on the same frame images. Precision order alternated AB/BA per
sample. The interval spans EASU alone or EASU + compute barrier + RCAS,
excluding upload, image setup, CPU wait, presentation and integration costs.
Min/median/nearest-rank p95 are in microseconds. Timestamp valid bits: 48;
period: 52.0833 ns. Counter-wrap ambiguity was rejected using the measured
host submit-to-fence interval. Thermal/power/frame-rate behavior and clocks
were not independently controlled or measured.

| Input → output | Path | Precision | Min µs | Median µs | P95 µs |
|---|---|---|---:|---:|---:|
| 479×269 → 957×537 | EASU | FP32 | 537.240 | 539.375 | 540.260 |
| 479×269 → 957×537 | EASU | FP16 | 561.510 | 562.396 | 562.865 |
| 479×269 → 957×537 | EASU + RCAS 0.35 | FP32 | 2345.156 | 2349.740 | 2355.469 |
| 479×269 → 957×537 | EASU + RCAS 0.35 | FP16 | 2326.823 | 2332.969 | 2338.854 |
| 479×269 → 957×537 | EASU + RCAS 1 | FP32 | 2338.854 | 2350.833 | 2353.385 |
| 479×269 → 957×537 | EASU + RCAS 1 | FP16 | 2328.021 | 2333.333 | 2336.146 |
| 800×450 → 1600×900 | EASU | FP32 | 1476.042 | 1483.646 | 1483.958 |
| 800×450 → 1600×900 | EASU | FP16 | 1546.406 | 1547.135 | 1551.302 |
| 800×450 → 1600×900 | EASU + RCAS 0.35 | FP32 | 6697.969 | 6714.531 | 6726.719 |
| 800×450 → 1600×900 | EASU + RCAS 0.35 | FP16 | 6553.594 | 6562.396 | 6569.375 |
| 800×450 → 1600×900 | EASU + RCAS 1 | FP32 | 6690.885 | 6710.625 | 6722.031 |
| 800×450 → 1600×900 | EASU + RCAS 1 | FP16 | 6554.219 | 6562.760 | 6572.083 |
| 960×540 → 1600×900 | EASU | FP32 | 1501.302 | 1502.292 | 1502.604 |
| 960×540 → 1600×900 | EASU | FP16 | 1542.448 | 1543.958 | 1544.896 |
| 960×540 → 1600×900 | EASU + RCAS 0.35 | FP32 | 6702.969 | 6725.000 | 6742.448 |
| 960×540 → 1600×900 | EASU + RCAS 0.35 | FP16 | 6547.604 | 6554.635 | 6562.344 |
| 960×540 → 1600×900 | EASU + RCAS 1 | FP32 | 6708.958 | 6731.042 | 6744.219 |
| 960×540 → 1600×900 | EASU + RCAS 1 | FP16 | 6549.687 | 6554.167 | 6564.635 |

At 800×450 → 1600×900 and strength 0.35, FP16 full-pass median was
6.562 ms versus 6.715 ms for FP32 (~2.3% lower); FP16 EASU alone was
1.547 ms versus 1.484 ms (~4.3% higher). This short synthetic test does not
establish a game gain or a durable performance ordering.

Machine-specific commands are omitted; see README.md for portable build guidance.
