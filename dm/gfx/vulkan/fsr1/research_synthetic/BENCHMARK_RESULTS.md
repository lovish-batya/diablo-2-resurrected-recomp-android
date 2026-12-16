# Synthetic Vulkan timestamp benchmark

The disconnected shader ran on Retroid Pocket Flip 2, Adreno 650, Vulkan
1.1.128. The display reported off before and after. Standard mode was supplied
as context, not independently verified or changed. No game or app was
launched, and no game data, captures, settings, or other app files were used.
The benchmark does not read GPU image contents.

The selected compute queue reported 48 timestamp valid bits,
`timestampPeriod=52.0833 ns`, and `timestampComputeAndGraphics=1`.
The code uses modular differences with the reported bit width and rejects
measurements whose host-observed submit-to-fence interval cannot exclude a
full wrap. The maximum host interval in this run was 12.288 ms; the timestamp
wrap period at the reported nominal period is approximately 169.7 days.

Each condition used a synthetic RGBA32F image, 3 warmup dispatches and
21 individually submitted, fence-waited timed dispatches. A timestamp at
top-of-pipe precedes each dispatch and one at bottom-of-pipe follows it.
Image upload, image transitions, command binding, write-order barriers and
host waits are outside the GPU timestamp interval. Interference, timestamp
commands, scheduling and GPU pipeline effects can still affect that interval.
The reported p95 is nearest-rank (20th of 21 sorted samples); median is 11th.

| Dimensions | Strength | Min (µs) | Median (µs) | P95 (µs) |
|---|---:|---:|---:|---:|
| 960×540 | 0.35 | 2029.479 | 2256.719 | 2260.729 |
| 960×540 | 1.00 | 2027.292 | 2287.760 | 2297.031 |
| 1600×900 | 0.35 | 5686.771 | 6312.083 | 6328.229 |
| 1600×900 | 1.00 | 6182.917 | 6357.448 | 6370.000 |
| 1920×1080 | 0.35 | 8198.073 | 9089.531 | 9120.469 |
| 1920×1080 | 1.00 | 9124.062 | 9142.187 | 9160.052 |

These are **isolated synthetic dispatch intervals**, not incremental game
frame cost. They exclude upload/transitions and CPU submission time, and
do not account for any integration copies, synchronization, contention or
other required passes. The brief run did not measure sustained thermals,
power, CPU cost, frame rate or game motion. No scene/UI boundary has been
proven, and this result does not authorize or demonstrate game integration.
Inputs and RGBA32F memory layout may differ substantially from game usage.
The memory allocator did not explicitly require device-local image memory.
The two strengths were run sequentially, not randomized; differences should
not be interpreted as a controlled comparison.

Prior actual GPU correctness testing is recorded separately in
`VULKAN_TEST_RESULTS.md`. For this benchmark the CPU reference and CPU shader
model were rerun successfully (243,037 checks and 25,920 synthetic pixels
respectively), the unchanged SPIR-V validated for Vulkan 1.1, and the
timestamp-math tests passed in optimized and ASan/UBSan builds. The benchmark
itself checks timestamps, not GPU output correctness.

Machine-specific commands are omitted; see README.md for portable build guidance.
