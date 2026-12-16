# Synchronous compute pipeline create diagnostic

Existing `CPU_TIMING` pipeline scopes include keying, cache lookup and guard
work and can be sampled; `pipeline_cache` misses and bypasses combine pipeline
types. `NVN PERF` `created/create_ms` is graphics-only. The HUD combines
successful graphics and compute creations, including surrounding work.
`gfx-pass-profile` measures GPU commands, not host pipeline creation;
pipeline executable statistics are not call-latency or frequency counters.
The compute warm-worker list preloads shader modules, not compute pipelines.

For a CMake **Debug** engine build only, put exactly `1` in
`gfx-compute-create-timing` beside the shader directory (on Android, in the
runtime directory containing `shaders`). One trailing LF or CRLF is allowed.
Remove it or use exactly `0` (also optionally followed by LF or CRLF) to
disable; the marker is read once during initialization. Other content,
including extra bytes following `1`, is rejected rather than enabled.
An absent marker or `0` is silently disabled. A rejected marker or an
open/read/close failure logs an explicit diagnostic and stays disabled.
Successful activation is logged once, before the optional initialization
self-test and later Vulkan initialization. Invalid configuration or an
already-initialized backend is rejected before the marker is read.
Non-Debug builds and builds defining `NDEBUG` exclude this diagnostic.
No extra clock reads occur while disabled.

`NVN COMPUTE_CREATE v=1` is cumulative since initialization, emitted on the
existing approximately 60-present PERF reporting boundary, with `present`
identifying that boundary. Subtract successive cumulative attempt counts and
present ordinals to characterize frequency; the first line includes startup
work. An interrupted or short run may have no final report. Counters cover
completed synchronous `pipeline_lookup` calls to `vkCreateComputePipelines`,
including failed calls, not cache hits, guard skips, unfinished calls, other
compute pipeline creation sites, shader compilation, or GPU dispatch. No shader
keys, contents or resource data are recorded.

`attempts`, `successes`, `failures` and `samples` count calls; `sum_ns` and
`max_ns` cover valid samples for successes and failures together.
`clock_errors` counts calls with failed, invalid, backwards or unrepresentable
monotonic samples; such calls remain in the outcome counts but not timings.
Counters saturate at `UINT64_MAX` and set `overflow=1`; treat any saturated
aggregate as incomplete. Treat nonzero `clock_errors` as incomplete timing
coverage. Wall time around the Vulkan call includes scheduling/preemption and
clock overhead, not GPU execution time. The diagnostic itself perturbs timing.
Nothing here establishes CPU/GPU bottlenecks or a prewarming benefit.

Host-only behavior test (no Vulkan or device required):

```
clang++ -std=c++17 -Wall -Wextra -Werror -UNDEBUG dm/gfx/vulkan/engine/tests/compute_create_timing_test.cpp -o /tmp/xbg-compute-create-test
/tmp/xbg-compute-create-test
clang++ -std=c++17 -Wall -Wextra -Werror -UNDEBUG dm/gfx/vulkan/engine/tests/compute_create_marker_test.cpp -o /tmp/xbg-compute-marker-test
/tmp/xbg-compute-marker-test
python3 dm/gfx/vulkan/engine/tests/compute_create_timing_wiring_test.py
```
