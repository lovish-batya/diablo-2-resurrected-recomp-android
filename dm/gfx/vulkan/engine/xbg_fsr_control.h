#pragma once

/* Present only in the Android Debug testprobe native library. Callers on
 * other builds must use weak linkage and check that both symbols exist.
 *
 * ENCODED means an FSR substitution and the guest draw were recorded for the
 * current request; it does not mean GPU completion or visual correctness.
 * FALLBACK means no substitution was encoded for the current request in the
 * last completed present interval. WAITING is used after a request changes
 * and until a draw/present resolves it. OFF means requested off, not that
 * previously submitted GPU work has retired.
 */
enum dm_fsr_testprobe_status {
    DM_FSR_TESTPROBE_OFF = 0,
    DM_FSR_TESTPROBE_WAITING = 1,
    DM_FSR_TESTPROBE_ENCODED = 2,
    DM_FSR_TESTPROBE_FALLBACK = 3
};

#ifdef __cplusplus
extern "C" {
#endif
/* requested must be 0 or 1. level 0..3 maps to RCAS 0, 0.2, 0.5, 1.0.
 * Invalid input fails closed to off and returns -2. Wrong process returns -1.
 * Explicit calls, including off, take precedence over the startup marker.
 * An already recording draw / already submitted frame may use the old value.
 */
int dm_fsr_testprobe_set(int requested, int level);
/* All pointers are required. Returns -1 for wrong process, -2 for null.
 * If set5 selected a strength unavailable in this legacy API, level is -1.
 */
int dm_fsr_testprobe_get(int *requested, int *level, int *status);
/* Five-stop API: level 0..4 selects RCAS 0, .25, .5, .75, 1.0.
 * Zero bypasses RCAS, not EASU. requested, validation, precedence and status
 * semantics match the legacy API. get5 returns level -1 for legacy .2.
 * This makes cross-API reads explicit rather than silently quantizing.
 */
int dm_fsr_testprobe_set5(int requested, int level);
int dm_fsr_testprobe_get5(int *requested, int *level, int *status);
#ifdef __cplusplus
}
#endif
