# Granny predecode staging budget

`DM_GRANNY_PRE_MB` (default 192 MiB) limits **reserved Granny staging
payload**, not process RAM. Each admitted candidate reserves its descriptor,
compressed copy, two aligned contexts, two output buffers and a context-write
bitmap, before allocating any of them. The normal two-pass decode and optional
self-test two-pass decode run sequentially, so the same reservation covers
either pair. Verify mode uses the same staging. The reservation is deliberately
conservative while a candidate is queued or decoding. Only after both temporary
normal-pass allocations have been freed, successful READY publication under the
Granny mutex subtracts one output's **allocated capacity** (`max(dlen, 1)`) and
one aligned context's allocation size. READY and claimed candidates retain
their descriptor, compressed copy, output, context and bitmap reservation.
Short output (`olen < dlen`) does not reduce the allocated-capacity charge.
Failed or stopped workers keep their full reservation until destruction, even
if some temporary allocations have already been freed. A zero budget admits none;
invalid, negative or overflowing values produce a fatal configuration error.

The limit excludes allocator overhead, the static hash table, worker stacks,
the guest decoder's own allocations, the source prefetch buffer and game
memory. It is not a combined TACT/Granny budget. It is not a measurement of
resident memory. Compared to the former ready-output-only limit, this can
reduce predecode hits; oversized or budget-exhausted candidates are skipped.
`DM_GRANNY_PRE=0` still disables replacement; otherwise replacement remains
the default. `DM_GRANNY_VERIFY` and `DM_GRANNY_SELFTEST` remain opt-in.

Ownership under the Granny mutex: queued entries belong to the queue; BUSY
entries belong to workers; READY entries belong to the table until claimed.
The claimant is then the sole owner until release or its thread exits. A
thread-specific destructor handles normal exit and deferred cancellation.
Shutdown unlinks queued and ready entries, but does not wait for BUSY workers,
admissions already allocating, or claimed entries. These retain reservations
until their own cleanup; admissions recheck stop before publishing. On hosts
that support pthread cancellation, workers disable it; Android's bionic does
not expose pthread cancellation. Workers observe the normal stop flag.
Foreground lookups do not wait
for background decode or budget availability; they use the original decoder
on a miss. Ordinary mutex/allocator and one-time initialization latency still
apply. The shutdown log is a snapshot, not a joined-worker final report.

The existing deferred-decode caveat on a failed game-side chunk read remains;
the synthetic tests are not proof of game-decoder equivalence. No device,
private game data or gameplay performance measurements are involved.

## Host-only regression suite

On macOS, from the repository root:

```sh
make -C dm/host/tests granny-budget
```

The same target is included in `make -C dm/host/tests run`. To run the test
directly:

```sh
clang -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -I dm/host -Wl,-dead_strip -o /tmp/t_granny_budget dm/host/tests/t_granny_budget.c
/tmp/t_granny_budget
/tmp/t_granny_budget init
/tmp/t_granny_budget init-stop
/tmp/t_granny_budget early-stop
DM_GRANNY_PRE=0 /tmp/t_granny_budget init
DM_GRANNY_VERIFY=1 /tmp/t_granny_budget init
```

The synthetic decoder tests admission and oversize rejection, pending
cancellation, two simultaneous workers and self-test, foreground fallback
while BUSY, successful replacement, verification and mismatch replay, claimed
ownership through shutdown and thread cancellation, late admission, injected
allocation/decoder/ownership-key failures, concurrent producers, and initialization.
Additional transition regressions block each real temporary free (including
self-test frees), race eight admissions before and after the READY transition,
stop at each blocked free, and block the last claimed-owner free. They check
that staging cannot be reused early, exactly one peak reservation fits alongside
the retained candidate, and claimed ownership keeps its reduced charge until
the final free completes. Zero decoded capacity, short output, two workers with
concurrent producers/claimants/shutdown, and zero final reservations are covered.
No timing or throughput conclusion follows from those tests.

Sanitizer builds on the same host:

```sh
clang -std=gnu11 -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -Wno-unused-function -I dm/host -Wl,-dead_strip -o /tmp/t_granny_budget_asan dm/host/tests/t_granny_budget.c
ASAN_OPTIONS=detect_leaks=0 /tmp/t_granny_budget_asan
clang -std=gnu11 -O1 -g -fsanitize=thread -fno-omit-frame-pointer -Wno-unused-function -I dm/host -Wl,-dead_strip -o /tmp/t_granny_budget_tsan dm/host/tests/t_granny_budget.c
TSAN_OPTIONS=halt_on_error=1 /tmp/t_granny_budget_tsan
```

Run each sanitizer binary with `init`, `init-stop`, and `early-stop` as well.
The installed macOS ASan runtime does not support leak detection; zero
reservations and unlinking are asserted by the tests instead.

## READY reservation transition validation

The production change is confined to successful READY publication in
`hle_granny.c`. Admission and publication share `g_gl`; the worker alone owns
BUSY state, and the mutex prevents shutdown or a claimant from observing a
partially updated reservation. The shrink occurs once, after `free(o2)` and
`free(c2)` return. Destruction snapshots the remaining per-entry charge and
subtracts it only after **all** retained frees return. Concurrent destruction
can only decrease the total while an admission holds the mutex. The transition
itself allocates nothing and adds no wait or eviction; per-candidate decoding,
worker count and TACT policy are unchanged. Additional admissions can consume
more CPU and retain more payload within the existing cap.

On this 64-bit host, with compressed bytes C and output capacity D:

```
peak reservation = C + 2 * max(D, 1) + 34,508
retained charge  = C +     max(D, 1) + 18,316
released at READY = max(D, 1) + 16,192
```

The descriptor is 104 bytes, aligned context 16,192 bytes, and bitmap 2,020
bytes. These constants describe this host's observed layout; production and
tests calculate sizes rather than hard-coding the descriptor size.

### Reproducible synthetic load

`test_granny_reservation_load.py` reuses the actual production source and host
test fixture with the previous synthetic expanding decoder. It tracks explicit
allocation requests/frees and asserts live payload never exceeds reservations.
It fills the default 192 MiB budget, pauses two workers with both pass pairs
and bitmaps allocated, waits for READY, then offers additional bursts after
completed bursts until another full peak reservation no longer fits. It finally
claims/releases one candidate and stops/joins workers, requiring zero remaining
payload and reservations. The initial candidate burst is identical before and
after; only the additional admissions differ.

Commands run from the repository root (all completed successfully):

```sh
make -C dm/host/tests B=/tmp/dm-granny-retained-normal granny-budget tact-prefetch
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  make -C dm/host/tests B=/tmp/dm-granny-retained-asan \
  GRANNY_TEST_FLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' \
  TACT_TEST_FLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' granny-budget tact-prefetch
TSAN_OPTIONS=halt_on_error=1 \
  make -C dm/host/tests B=/tmp/dm-granny-retained-tsan \
  GRANNY_TEST_FLAGS='-O1 -g -fsanitize=thread -fno-omit-frame-pointer' \
  TACT_TEST_FLAGS='-O1 -g -fsanitize=thread -fno-omit-frame-pointer' granny-budget tact-prefetch
python3 -B dm/host/tests/test_granny_reservation_load.py
python3 -B dm/host/tests/test_granny_reservation_load.py --sanitize address
python3 -B dm/host/tests/test_granny_reservation_load.py --sanitize thread
```

Before the production edit, the new blocked-free test failed at
`g_gout == kept` after READY (`make` exit 2). The pre-edit production file was
preserved as `/tmp/dm-granny-before-retained.c`, SHA-256
`497cf00c7682c54702167717b3de13a5d9d551f79e7e4b9dedcf40ceab7b8484`.
It already includes the preceding budget/ownership work; it is **not** Git HEAD.
The load above also passed all three modes against that snapshot:

```sh
python3 -B dm/host/tests/test_granny_reservation_load.py --source /tmp/dm-granny-before-retained.c --legacy
python3 -B dm/host/tests/test_granny_reservation_load.py --sanitize address --source /tmp/dm-granny-before-retained.c --legacy
python3 -B dm/host/tests/test_granny_reservation_load.py --sanitize thread --source /tmp/dm-granny-before-retained.c --legacy
```

On another machine, supply the corresponding pre-edit source snapshot.
`--legacy` selects assertions for the old charge policy; it does not rewrite
the source or bypass assertions. The script prints the compiled source hash.

One normal before/after run (MiB = 1,048,576 bytes):

| Candidate C → D | Final admitted before → after | READY payload MiB before → after | Peak requested MiB before → after |
|---|---:|---:|---:|
| 64 KiB → 64 KiB | 871 → 1,347 | 124.0892 → 191.9037 | 124.1671 → 191.9817 |
| 256 KiB → 1 MiB | 84 → 150 | 106.4673 → 190.1201 | 108.4962 → 191.1356 |
| 256 KiB → 4 MiB | 23 → 44 | 98.1518 → 187.7686 | 106.1807 → 191.7840 |
| 1 MiB → 8 MiB | 11 → 20 | 99.1921 → 180.3493 | 115.2211 → 188.3648 |

With SELFTEST enabled, 256 KiB → 1 MiB also admitted 84 → 150 candidates,
with identical READY payload; that normal run's peak requested bytes were
113,766,540 → 200,420,168. Peaks can vary with thread scheduling. In all normal
and sanitized runs, requested-byte and reservation peaks remained at or below
201,326,592 bytes, and final cleanup was zero. This uses headroom for more
cached payload; it is **not a reduction in peak process memory**. Candidate
sizes/ratios are synthetic, not a measured game distribution.

### Android compilation

The changed source and adjacent TACT source were compiled with NDK
29.0.14206865, API 31, using the Android host C flags and compatibility headers:

```sh
../../tools/android-build/sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang --target=aarch64-linux-android31 -std=gnu17 -O1 -g -Wall -Wno-unused-function -fno-strict-aliasing -I dm/host -I dm/android/compat/include -include dm/android/compat/include/dm_android_compat.h -c dm/host/hle_granny.c -o /tmp/dm-granny-retained-android.o
../../tools/android-build/sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang --target=aarch64-linux-android31 -std=gnu17 -O1 -g -Wall -Wno-unused-function -fno-strict-aliasing -I dm/host -I dm/android/compat/include -include dm/android/compat/include/dm_android_compat.h -c dm/host/hle_tact.c -o /tmp/dm-tact-retained-android.o
../../tools/android-build/sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/darwin-x86_64/bin/llvm-readelf -h /tmp/dm-granny-retained-android.o /tmp/dm-tact-retained-android.o
git diff --check
```

Both compiles succeeded and outputs were verified ELF64 AArch64. Granny emitted
no warnings; unchanged TACT emitted two existing `%llx`/`%llu` format warnings
at line 301. This is Android translation-unit compilation, not a full APK or
link requiring privately generated game headers. No renderer files, device,
private assets or GPU captures were used. No gameplay or RSS/PSS gain is claimed.

## Stop unfinished worker decoding

After shutdown, a BUSY result cannot be published. `pre_decode` now checks stop
before allocating and between chunks, and discards a partial pass without
counting it as a decode failure. An already-running decoder call is not
interrupted. The BUSY entry remains reserved until its owner finishes freeing
all allocations; READY/claimed ownership and foreground fallback are unchanged.
The host regression stops at the first and last chunk of every normal and
self-test pass and checks that no later call, false failure, publication or
reservation leak occurs. Existing tests cover foreground fallback, failures,
two workers, claimed candidates and reservation transitions.

Five interleaved local synthetic runs paused the first of four chunks until
`granny_finish` returned. Each synthetic decode call executes 400,000
arithmetic iterations. Counts include the in-progress call and candidate
allocations:

| Mode | Decoder calls before → after | Allocation calls before → after | Post-stop wall median, ms before → after |
|---|---:|---:|---:|
| Normal | 8 → 1 | 7 → 4 | 5.413 → 4.264 |
| SELFTEST | 16 → 1 | 11 → 4 | 11.149 → 5.383 |

The same five runs without stopping decoded 64 candidates: normal mode had
512 calls and 448 allocation calls both before and after; SELFTEST had 1,024
and 704. Active wall medians were 201.944 → 201.279 ms and 404.621 →
405.863 ms respectively. These unpinned host timings were noisy (one stopped
run after the change took 23.251 ms); they establish no gameplay, latency or
throughput improvement. Only the avoided synthetic calls and allocations are
deterministic. No device or private data was used.

The baseline executable `/tmp/granny-stop-before` was built before this edit
with SHA-256 `65da238b0a24cdb6343318b0113f312c85424c3b80dd336da7a3ffda1cd9881a`;
the after executable `/tmp/dm-granny-stop-normal/t_granny_budget` had SHA-256
`c6d0932ec743f6e7223dfe392ba3bc44bc9addaab8cd5f6e92048a18318d376c`. These
temporary executables are local and may be removed by the system.

```sh
clang -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -I dm/host -Wl,-dead_strip -o /tmp/granny-stop-before dm/host/tests/t_granny_budget.c
make -C dm/host/tests B=/tmp/dm-granny-stop-normal granny-budget
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 make -C dm/host/tests B=/tmp/dm-granny-stop-asan GRANNY_TEST_FLAGS='-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer' granny-budget
TSAN_OPTIONS=halt_on_error=1 make -C dm/host/tests B=/tmp/dm-granny-stop-tsan GRANNY_TEST_FLAGS='-O1 -g -fsanitize=thread -fno-omit-frame-pointer' granny-budget
python3 -B dm/host/tests/test_granny_reservation_load.py
../../tools/android-build/sdk/ndk/29.0.14206865/toolchains/llvm/prebuilt/darwin-x86_64/bin/clang --target=aarch64-linux-android31 -std=gnu17 -O1 -g -Wall -Wno-unused-function -fno-strict-aliasing -I dm/host -I dm/android/compat/include -include dm/android/compat/include/dm_android_compat.h -c dm/host/hle_granny.c -o /tmp/dm-granny-stop-android.o
file /tmp/dm-granny-stop-android.o
for i in 1 2 3 4 5; do
  /tmp/granny-stop-before stop-probe 0 8 7
  /tmp/dm-granny-stop-normal/t_granny_budget stop-probe 0 1 4
  /tmp/granny-stop-before stop-probe 1 16 11
  /tmp/dm-granny-stop-normal/t_granny_budget stop-probe 1 1 4
  /tmp/granny-stop-before active-probe 0
  /tmp/dm-granny-stop-normal/t_granny_budget active-probe 0
  /tmp/granny-stop-before active-probe 1
  /tmp/dm-granny-stop-normal/t_granny_budget active-probe 1
done
```

The baseline compile command must be run against the pre-edit source; compiling
the current source with that command does not recreate the baseline.
The host suites and allocation workload passed; Android compilation produced
an AArch64 object without linking or running it. ASan leak detection was
unavailable on this host.
