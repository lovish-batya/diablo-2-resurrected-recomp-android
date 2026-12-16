#!/usr/bin/env python3
"""Host allocation-request probe, not an RSS or game performance benchmark.

Reuses t_granny_budget.c and the production source with a synthetic expanding
decoder. All fixtures are public synthetic bytes; builds live in a temporary
directory. --source OLD.c --legacy measures the pre-READY-shrink implementation.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

TESTS = Path(__file__).resolve().parent
TRACKING = r"""
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
// Tentative declaration of the production counter used below.
static _Atomic int64_t g_gout;
static struct { void *p; size_t n; } allocations[16384];
static pthread_mutex_t tracking_lock = PTHREAD_MUTEX_INITIALIZER;
static size_t live_bytes, peak_bytes;
static _Atomic int bitmap_count, bitmap_release;
static void *track(void *p, size_t n) {
    if (!p) return p;
    pthread_mutex_lock(&tracking_lock);
    size_t i;
    for (i = 0; i < 16384 && allocations[i].p; i++) {}
    assert(i < 16384);
    allocations[i].p = p; allocations[i].n = n;
    live_bytes += n;
    if (live_bytes > peak_bytes) peak_bytes = live_bytes;
    int64_t reserved = atomic_load(&g_gout);
    assert(reserved >= 0 && live_bytes <= (uint64_t)reserved);
    pthread_mutex_unlock(&tracking_lock);
    return p;
}
static void *tracked_malloc(size_t n) { return track(malloc(n), n); }
static void *tracked_aligned(size_t a, size_t n) { return track(aligned_alloc(a, n), n); }
static void *tracked_calloc(size_t n, size_t m) {
    void *p = track(calloc(n, m), n * m);
    if (p && n * m == 2020) {
        atomic_fetch_add(&bitmap_count, 1);
        while (!atomic_load(&bitmap_release)) usleep(1000);
    }
    return p;
}
static void tracked_free(void *p) {
    if (!p) return;
    pthread_mutex_lock(&tracking_lock);
    size_t i;
    for (i = 0; i < 16384 && allocations[i].p != p; i++) {}
    assert(i < 16384);
    free(p);
    live_bytes -= allocations[i].n; allocations[i].p = NULL;
    int64_t reserved = atomic_load(&g_gout);
    assert(reserved >= 0 && live_bytes <= (uint64_t)reserved);
    pthread_mutex_unlock(&tracking_lock);
}
static size_t live(void) {
    pthread_mutex_lock(&tracking_lock);
    size_t n = live_bytes;
    pthread_mutex_unlock(&tracking_lock);
    return n;
}
#define malloc tracked_malloc
#define calloc tracked_calloc
#define aligned_alloc tracked_aligned
#define free tracked_free
#define main focused_main
"""
PROBE = r"""
#undef main
#undef malloc
#undef calloc
#undef aligned_alloc
#undef free
static uint32_t expand_ratio;
static uint64_t expand_decode(uint64_t c, uint64_t p, uint64_t n) {
    uint8_t *ctx = (uint8_t *)c; uint64_t pos, end, used;
    memcpy(&pos, ctx + 8, 8); memcpy(&end, ctx + 24, 8);
    memcpy(&used, ctx + 0x80, 8);
    uint64_t bytes = n * expand_ratio;
    if (pos > end || bytes > end - pos) return 0;
    memset((void *)pos, *(uint8_t *)p, bytes);
    pos += bytes; used += n;
    memcpy(ctx + 8, &pos, 8); memcpy(ctx + 0x80, &used, 8);
    return 1;
}
static void wait_done(uint32_t count) {
    for (int i = 0; i < 10000 && atomic_load(&g_ndone) < count; i++) usleep(1000);
    assert(atomic_load(&g_ndone) == count && !atomic_load(&g_nfail));
}
int main(int argc, char **argv) {
    assert(argc == 4); alarm(60);
    uint32_t c = strtoul(argv[1], NULL, 10), d = strtoul(argv[2], NULL, 10);
    assert(c && d && d % c == 0);
    pthread_once(&g_fns_once, fake_functions_once);
    pthread_once(&g_once, fake_setup_once);
    reset(192LL << 20);
    g_gself = atoi(argv[3]); g_dec = expand_decode; expand_ratio = d / c;
    // Fixture source is not owned by Granny, and is intentionally not tracked.
    uint8_t *input = malloc(c); assert(input); memset(input, 0x5a, c);
    int64_t full = cost(c, d), actual_kept = retained_cost(c, d);
    int64_t ready_reservation = PROBE_LEGACY ? full : actual_kept;
    uint32_t initial_count = (uint32_t)(g_gcap / full); assert(initial_count >= 2);
    for (uint32_t i = 0; i <= initial_count; i++) g_add(input, c, 0, c, d);
    assert(atomic_load(&g_nseg) == initial_count && atomic_load(&g_nbudget) == 1);
    size_t queued = live();
    assert(queued == initial_count * ((size_t)c + sizeof(gseg)));
    pthread_t workers[2] = {worker_start(), worker_start()};
    for (int i = 0; i < 10000 && atomic_load(&bitmap_count) < 2; i++) usleep(1000);
    assert(atomic_load(&bitmap_count) == 2);
    size_t busy = live();
    assert(busy == queued + 2 * (size_t)(full - c - sizeof(gseg)));
    assert(atomic_load(&g_gout) == initial_count * full);
    atomic_store(&bitmap_release, 1);
    wait_done(initial_count);
    size_t initial_ready = live();
    assert(initial_ready == initial_count * (size_t)actual_kept);
    assert(atomic_load(&g_gout) == initial_count * ready_reservation);
    // Offer another burst after each completed burst. No hit/eviction/release
    // changes candidate count; only the READY reservation policy differs.
    for (;;) {
        uint32_t previous = atomic_load(&g_nseg), count = previous;
        for (;;) {
            g_add(input, c, 0, c, d);
            uint32_t next = atomic_load(&g_nseg);
            if (next == count) break;
            count = next;
        }
        wait_done(count);
        if (count == previous) break;
    }
    uint32_t count = atomic_load(&g_nseg);
    uint32_t expected = PROBE_LEGACY ? initial_count :
        (uint32_t)((g_gcap - full) / actual_kept + 1);
    assert(count == expected);
    size_t ready = live();
    assert(ready == count * (size_t)actual_kept);
    assert(atomic_load(&g_gout) == count * ready_reservation);
    int64_t reserved = atomic_load(&g_gout), reservation_peak = atomic_load(&g_gpeak);
    gseg *claimed = g_lookup(c, input, c < G_CHUNK ? c : G_CHUNK);
    assert(claimed && claimed->reserved == ready_reservation);
    assert(live() == ready && atomic_load(&g_gout) == reserved);
    g_release(claimed);
    granny_finish("synthetic allocation probe");
    for (int i = 0; i < 2; i++) assert(!pthread_join(workers[i], NULL));
    assert(!live() && !atomic_load(&g_gout));
    assert(peak_bytes <= (uint64_t)reservation_peak && reservation_peak <= g_gcap);
    printf("c=%u d=%u selftest=%d sizeof_gseg=%zu initial_admitted=%u "
           "initial_queued=%zu initial_two_busy=%zu initial_ready=%zu "
           "final_admitted=%u final_ready=%zu final_reserved=%lld "
           "peak_requested=%zu peak_reserved=%lld cleanup=0\n",
           c, d, g_gself, sizeof(gseg), initial_count, queued, busy, initial_ready,
           count, ready, (long long)reserved, peak_bytes, (long long)reservation_peak);
    free(input);
}
"""


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sanitize", choices=("normal", "address", "thread"), default="normal")
    parser.add_argument("--source", type=Path, default=TESTS.parent / "hle_granny.c")
    parser.add_argument("--legacy", action="store_true", help="Expect full reservations at READY")
    args = parser.parse_args()
    production = args.source.resolve()
    fixture = (TESTS / "t_granny_budget.c").read_text()
    needle = '#include "../hle_granny.c"'
    assert fixture.count(needle) == 1
    fixture = fixture.replace(needle, "#include " + json.dumps(str(production)))
    source = TRACKING + fixture + PROBE
    flags = {
        "normal": [],
        "address": ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"],
        "thread": ["-fsanitize=thread", "-fno-omit-frame-pointer"],
    }[args.sanitize]
    env = os.environ.copy()
    for key in list(env):
        if key.startswith("DM_GRANNY_"):
            env.pop(key)
    env.update(ASAN_OPTIONS="detect_leaks=0:halt_on_error=1",
               UBSAN_OPTIONS="halt_on_error=1", TSAN_OPTIONS="halt_on_error=1")
    print(f"source_sha256={hashlib.sha256(production.read_bytes()).hexdigest()} "
          f"legacy={args.legacy} sanitize={args.sanitize}", flush=True)
    with tempfile.TemporaryDirectory(prefix="granny-reservation-load-") as directory:
        executable = Path(directory) / "probe"
        subprocess.run(["clang", "-std=gnu11", "-O1", "-g", *flags,
                        "-Wno-macro-redefined", "-Wno-unused-function",
                        "-I", str(TESTS), "-I", str(TESTS.parent), "-Wl,-dead_strip",
                        f"-DPROBE_LEGACY={int(args.legacy)}", "-x", "c", "-",
                        "-o", str(executable)], input=source, text=True, check=True, env=env)
        for c, d, selftest in ((65536, 65536, 0), (262144, 1048576, 0),
                              (262144, 4194304, 0), (1048576, 8388608, 0),
                              (262144, 1048576, 1)):
            result = subprocess.run([str(executable), str(c), str(d), str(selftest)],
                                    capture_output=True, text=True, env=env, timeout=90)
            if result.returncode:
                print(result.stdout, result.stderr)
                result.check_returncode()
            print(result.stdout, end="", flush=True)


if __name__ == "__main__":
    main()
