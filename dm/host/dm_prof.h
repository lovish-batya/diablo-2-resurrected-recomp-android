// Optional host pump diagnostics, cached at first use:
// DM_PUMP_PROF=1 retains Apple thread_selfcounts instruction profiling.
// DM_PUMP_TIME_PROF=1 selects CLOCK_THREAD_CPUTIME_ID instead, including when
// both switches are set. No switch means no counter reads. Time is CPU time on
// the calling thread, not elapsed latency, GPU time, or statistical sampling.
// Each 600-controller-read/server-tick window reports inclusive per-pump
// averages; controller reads are not rendered/presented frames. Nested pumps
// overlap, so their sum is not total thread CPU time. Failed/overflowing or
// non-monotonic clock windows are discarded, not reported as zero/partial data.
// Monotonic comparisons reset at window boundaries; they do not reliably
// detect a change of owning thread within a window.
// Table 0 belongs to the main thread, table 1 to the server tick thread; each
// table is accessed by its owning thread only, without locks.
#pragma once
#include <stdint.h>
int dm_ipf_on(void);
uint64_t dm_ipf_sample(int table);
void dm_ipf_finish(int table, const char *name, uint64_t start);
void dm_ipf_frame(int table);   // table 0 = main thread controller read, 1 = server tick
#define DM_PROF(table, name, stmt) do { if (dm_ipf_on()) { uint64_t _p0 = dm_ipf_sample(table); stmt; dm_ipf_finish(table, name, _p0); } else { stmt; } } while (0)
