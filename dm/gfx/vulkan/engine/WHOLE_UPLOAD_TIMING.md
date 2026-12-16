# Whole-image upload CPU diagnostic

The reported startup image/hash scope measurements motivate attribution, not an
optimization: image scope includes more than preparation and staging. The earlier
4,634 native BC / zero decoded image counts make actual native BC worth separating.
Neither CPU scope ranges nor one loading long-frame record establish a gain.
Windows can cross loading/menu/town checkpoints; instrumentation adds overhead.

## Enable (Debug only, default off)

CMake Debug defines `XBG_WHOLE_UPLOAD_DIAGNOSTIC`; `NDEBUG` excludes it even if
that macro is manually supplied. Put exactly `1` in `gfx-upload-cpu-timing`
beside the shader directory. One trailing LF or CRLF is accepted. Missing or
exactly `0` disables silently. Empty/malformed/extra content and open/read/close
errors explicitly log rejection and remain disabled. This reuses the bounded
four-byte strict compute-marker parser, not its compute-specific messages.
Read once during initialization, after config/already-initialized checks.
No environment override, polling, or dependence on `gfx-perf-sample`.

When disabled, no diagnostic clock reads, counter increments or reports occur.
Initialization resets the aggregate; release builds contain no diagnostic path.
Existing renderer timers/logging remain unchanged.

## Coverage and meanings

Only the actual whole CPU upload branch of `get_image_slow` is instrumented,
after its identical-content skip. No hash-only/cache-hit/skip/image-creation
work is counted. `native_bc` means `!im.decoded` and NVN format `0x41..0x50`;
`other` includes decoded BC, uncompressed color, depth and ASTC.
The existing native-BC selection and driver policies are unchanged.

Each representation has four fixed aggregates:

* `prepare`: scratch/layout/region construction, deswizzle, packing and any BC
  decode, ending before staging. Includes CPU allocation/first-touch within that
  preparation. It is not a pure deswizzle timer.
* `allocate`: original `recording_slot().stream.alloc(n)`. Includes retirement
  waits and chunk creation/mapping when triggered, not just allocator arithmetic.
* `memcpy`: only the existing scratch-to-mapped staging memcpy. The existing
  `EngineRead` guard's construction/destruction is outside the timer. Like
  `stream_buffer(n,data,n,false)`, both guard and memcpy are skipped when data
  is null or n is zero; no copy clocks, calls or bytes are recorded for a skip.
* `flush`: only actual non-coherent `Buffer::flush()` calls. Coherent no-ops
  instead increment `coherent_skips`, reported on the flush row.

Preparation/allocate/memcpy `bytes` are the staged span, including alignment gaps;
they are not useful texel bytes, guest storage bytes, or GPU bandwidth.
Flush `bytes` are associated staged spans, **not flushed bytes**: the existing
non-coherent operation still flushes `VK_WHOLE_SIZE`. No range/batching changes.
The allocation limit, mapped pointer, nonzero buffer offset, memcpy length,
guard lifetime and slot-fence ownership are preserved.

Regional `CopyBufferToTexture` staging, guest-memory mirrors, texture readbacks,
unrelated `stream_buffer` users, GPU copies/barriers/submission, presentation,
post-upload hashing and differential verification are excluded. A regional
request can require an initial whole-image upload: that actual whole upload
counts here, but the subsequent regional operation does not.
There are no GPU timestamps or added GPU/synchronization calls.
No content, identities, addresses or per-upload logs are collected.

## Reporting and validity

Eight fixed `NVN WHOLE_UPLOAD_CPU v=1` rows are emitted at each existing
approximately 60-present PERF boundary (two representations x four phases).
All counts are cumulative since initialization; report/present/submission
ordinals identify the boundary. Idle rows can repeat unchanged. No final
shutdown report is promised: a short/interrupted run can have no report.

`calls`/`bytes` include completed phases with invalid clocks; `samples` and
`timed_bytes` include valid samples only. `sum_ns`/`max_ns` cover those samples.
`clock_errors` counts failed, invalid, backwards or unrepresentable intervals.
All sums/counts saturate at `UINT64_MAX`, setting a sticky global `overflow=1`.
Reject saturated deltas; treat clock errors as incomplete coverage.
Maxima are cumulative and cannot be differenced.
For completed allocations with non-null, nonzero input, prepare/allocate/memcpy
call and byte totals should agree. Null input still allocates and follows the
original flush path without copying or zero-filling; memcpy totals can therefore
be smaller without a clock error. Flush calls plus coherent skips should equal
completed allocations per representation.
A fatal interruption can leave partial phases; this does not force cleanup or
change error behavior. In particular, the production arena rejects n=0 before
guard/copy/flush in both helpers. No early return or valid zero-sized allocation
is introduced: preparation can have completed with zero bytes, but a rejected
allocation has no completed allocation sample, memcpy, flush or coherent skip.

Enabled overhead for completed non-null, nonzero inputs is six clock reads per
whole upload on coherent memory, eight on non-coherent memory. Skipped copies
save two clock reads; a rejected allocation has only its initial allocation
clock read (in addition to preparation clocks). There is fixed aggregate
arithmetic and eight log
rows per report. No per-mip/block clocks, new buffers, locks or atomics.
No clock-overhead subtraction is applied. Wall elapsed includes preemption,
faults and clock overhead. Compare equivalent disabled/enabled runs; values
near instrumentation cost are unresolved. The diagnostic itself is not a
microbenchmark or presentation/GPU latency measurement.

Repeated native-BC memcpy dominance would justify a direct-staging experiment,
not predict its gain (deswizzling directly into mapped memory can cost more).
Preparation dominance calls for narrower attribution first; allocation dominance
calls for distinguishing waits/chunk creation; non-coherent flush dominance
requires confirming actual memory selection and frequency before considering
any separately reviewed change. These counters do not measure changed-block
density and cannot justify partial GPU updates.

## Host-only validation

```
clang++ -std=c++17 -Wall -Wextra -Werror -UNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer dm/gfx/vulkan/engine/tests/whole_upload_timing_test.cpp -o /tmp/xbg-whole-upload-test
/tmp/xbg-whole-upload-test
python3 -B dm/gfx/vulkan/engine/tests/whole_upload_timing_wiring_test.py --sanitize
clang++ -std=c++17 -Wall -Wextra -Werror -UNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer dm/gfx/vulkan/engine/tests/compute_create_marker_test.cpp -o /tmp/xbg-upload-marker-test
/tmp/xbg-upload-marker-test
```

The behavioral test covers disabled gating, representation boundaries, phase
isolation, bytes, valid/invalid clocks and saturation. Wiring tests execute the
production staging helpers with synthetic CPU memory and mocks (including
nonzero offsets, guard ordering, coherent/non-coherent behavior, null/zero
inputs and the production arena's zero-size rejection), and verify
whole-only placement, Debug gating and reporting. Marker tests exercise the
reused parser's failures. These are not Vulkan execution/device evidence.

### Implementation validation (host only)

The commands above passed with Apple clang 21, ASan and UBSan. Also passed:

```
python3 -B dm/gfx/vulkan/engine/tests/copy_stride_test.py
python3 -B dm/gfx/vulkan/engine/tests/test_read_preflight_order.py
python3 -B dm/gfx/vulkan/engine/tests/compute_create_timing_wiring_test.py
python3 -B dm/gfx/vulkan/engine/tests/image_slab_snapshot_wiring_test.py
clang++ -std=c++17 -Wall -Wextra -Werror -UNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer dm/gfx/vulkan/engine/tests/compute_create_timing_test.cpp -o /tmp/xbg-upload-compute-test
/tmp/xbg-upload-compute-test
git diff --check
```

Integrated Android object compilation passed using the locally available NDK
29.0.14206865 (set `NDK` to that installation; no device or assets):

```
# NDK is the configured local NDK 29.0.14206865 installation directory.
"$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang++" --target=aarch64-linux-android29 -std=c++17 -O1 -fno-strict-aliasing -Wno-format -Wno-unknown-warning-option -Idm/gfx/nvn/include -DXBG_WHOLE_UPLOAD_DIAGNOSTIC=1 -DXBG_COMPUTE_CREATE_DIAGNOSTIC=1 -DXBG_IMAGE_SLAB_DIAGNOSTIC=1 -c dm/gfx/vulkan/engine/xbg_game.cpp -o /tmp/xbg-game-upload-debug.o
"$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang++" --target=aarch64-linux-android29 -std=c++17 -O1 -fno-strict-aliasing -Wno-format -Idm/gfx/nvn/include -DNDEBUG -DXBG_WHOLE_UPLOAD_DIAGNOSTIC=1 -c dm/gfx/vulkan/engine/xbg_game.cpp -o /tmp/xbg-game-upload-release.o
"$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang++" --target=aarch64-linux-android29 -std=c++17 -O1 -fno-strict-aliasing -Wno-format -Idm/gfx/nvn/include -c dm/gfx/vulkan/engine/xbg_game.cpp -o /tmp/xbg-game-upload-no-macro.o
clang++ -std=c++17 -UNDEBUG -fsanitize=address,undefined -fno-omit-frame-pointer -idirafter "$NDK/toolchains/llvm/prebuilt/darwin-x86_64/sysroot/usr/include" dm/gfx/vulkan/engine/tests/native_bc_policy_test.cpp dm/gfx/vulkan/engine/xbg_blit.cpp -o /tmp/xbg-upload-bc-test
/tmp/xbg-upload-bc-test
python3 -B -c 'from pathlib import Path; debug=Path("/tmp/xbg-game-upload-debug.o").read_bytes(); assert b"NVN WHOLE_UPLOAD_CPU" in debug and b"gfx-upload-cpu-timing" in debug; release=Path("/tmp/xbg-game-upload-release.o").read_bytes(); off=Path("/tmp/xbg-game-upload-no-macro.o").read_bytes(); assert all(b"NVN WHOLE_UPLOAD_CPU" not in x and b"gfx-upload-cpu-timing" not in x for x in (release,off))'
```

This is compilation, not a linked APK or Vulkan execution check.
The stock WASM texture regression command could not link with the host compiler
(no WASM linker/runtime on PATH):

```
python3 -B dm/gfx/vulkan/engine/tests/texture_cache_regression.py --compiler clang++
```

Its unchanged production registration/hash extraction passed instead through
this temporary native ASan/UBSan adapter (not WASM validation):

```
python3 -B -c 'import runpy, subprocess, sys; real=subprocess.run; exe=None

def native(command, **kw):
 global exe
 if "--target=wasm32" in command:
  exe=command[-1]; source=command[-3]; args=["clang++","-std=c++17","-ffreestanding","-fno-exceptions","-fno-rtti","-fsanitize=address,undefined","-fno-omit-frame-pointer",source,"-x","c++","-","-o",exe]; return real(args,input="extern \"C\" int run_tests(); extern \"C\" int main(){return run_tests();}\n",text=True,**kw)
 if command[0]=="node":
  result=real([exe],**kw); print("PASS texture_cache_regression production extraction via native ASan/UBSan adapter (not WASM)"); return result
 return real(command,**kw)
subprocess.run=native
sys.argv=["texture_cache_regression.py","--compiler","clang++"]
runpy.run_path("dm/gfx/vulkan/engine/tests/texture_cache_regression.py",run_name="__main__")'
```
