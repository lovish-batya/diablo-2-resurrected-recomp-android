# Host pump diagnostics

The profiler is off by default. When the game process is started with
`DM_PUMP_TIME_PROF=1` in its environment, it measures the calling thread's
`CLOCK_THREAD_CPUTIME_ID` around the existing instrumented host pumps. It emits
one line per 600 main-thread controller reads or server ticks, in microseconds
of CPU time per read/tick. Controller reads may occur multiple times per
rendered/presented frame; they are not a frame counter. This is not wall latency, GPU time,
device-wide sampling, or an instruction count. CPU time excludes time when the
thread is not running; instrumentation adds overhead.

The reported per-pump values are inclusive. Some pumps contain other
instrumented pumps, so the sum double-counts overlap and is not total thread
CPU time. Missing/failed clock readings, backward counters, numeric overflow,
table capacity exhaustion, and windows with no pump samples produce an
unavailable window rather than a partial or zero-valued result. The next
600-callback window starts fresh, including the monotonic comparison. A change
of owning thread within a window is not necessarily detected.

`w.player.loot`, `w.player.buff`, and `w.player.pick` time the player lookups
at the loot-filter, autobuff, and potion-pickup call sites, respectively.
Each value is the scope's sum over the 600-controller-read window divided by
600, in microseconds per controller read, not per invocation or rendered
frame. The pickup lookup is gated and may not run on every read. No invocation
counts are recorded; a zero or absent value does not establish a call count.
The intervals include slot/address resolution and errno bookkeeping, as well
as the guest call. They overlap the inclusive `w.potpick` and `world` scopes
and must not be added to them. These scopes also appear in instruction mode.

`DM_PUMP_PROF` retains the existing Apple instruction counter mode. If both
switches are enabled, time mode wins and a diagnostic says so. Set the
environment before first profiler use; selection is cached. For Android's
Debug-only `android-debug.env` path, see `dm/android/README.md`. Do not change
device permissions for profiling.

Run focused deterministic and native-clock tests with:

```
python3 dm/host/tests/test_dm_prof.py -v
python3 dm/host/tests/test_potpick_lookup_prof.py -v
```

These are correctness checks, not gameplay performance measurements. Compare
representative, repeatable workloads with equivalent build, device, thermal,
and display conditions; collect acceptance measurements without instrumentation.
