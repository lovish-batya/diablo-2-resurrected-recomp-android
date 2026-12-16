#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../dm_prof.h"

static int clocks, counts, statements, fault;

int dm_test_clock(clockid_t id, struct timespec *ts) {
    assert(id == CLOCK_THREAD_CPUTIME_ID);
    int n = ++clocks;
    errno = EINVAL; /* The diagnostic must not leak clock errno to gameplay. */
    if (((fault == 1 || fault == 10) && n == 1) || (fault == 2 && n == 2)) return -1;
    uint64_t ns = 5999999000ULL + (uint64_t)(n - 1) * 2000;
    if (fault == 3 && n == 2) ns -= 4000; /* end before start */
    if (fault == 4 && n == 3) ns -= 4000; /* next start before last end */
    if ((fault == 9 || fault == 10) && n > 2400) ns -= 4800000; /* new thread, next window */
    if (fault == 7 || fault == 8) {
        assert(n <= 4);
        ns = n == 1 ? 0 : n == 2 ? 1 : n == 3 ? UINT64_MAX - 2 : UINT64_MAX - 1;
    }
    ts->tv_sec = (time_t)(ns / 1000000000ULL);
    ts->tv_nsec = (long)(ns % 1000000000ULL);
    if (fault == 5 && n == 1) ts->tv_nsec = 1000000000L;
    if (fault == 6 && n == 1) ts->tv_sec = (time_t)20000000000LL;
    return 0;
}

int dm_test_selfcounts(int type, void *buf, size_t nbytes) {
    assert(type == 1 && nbytes == 2 * sizeof(uint64_t));
    uint64_t *c = buf;
    c[0] = (uint64_t)++counts * 3000;
    c[1] = 0;
    return 0;
}

static void pump(int table) {
    errno = EDOM;
    DM_PROF(table, "alpha", ++statements);
    assert(errno == EDOM);
    DM_PROF(table, "beta", ++statements);
    assert(errno == EDOM);
    dm_ipf_frame(table);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    if (!strcmp(argv[1], "off")) {
        for (int i = 0; i < 600; i++) pump(0);
        assert(statements == 1200 && clocks == 0 && counts == 0);
    } else if (!strcmp(argv[1], "time") || !strcmp(argv[1], "both")) {
        for (int i = 0; i < 600; i++) pump(0);
        for (int i = 0; i < 600; i++) pump(1);
        assert(statements == 2400 && clocks == 4800 && counts == 0);
    } else if (!strcmp(argv[1], "instr")) {
        for (int i = 0; i < 600; i++) pump(0);
        assert(statements == 1200 && clocks == 0 && counts == 2400);
    } else if (!strcmp(argv[1], "nested")) {
        for (int i = 0; i < 600; i++) {
            DM_PROF(0, "outer", DM_PROF(0, "inner", ++statements));
            dm_ipf_frame(0);
        }
        assert(statements == 600 && clocks == 2400);
    } else if (!strcmp(argv[1], "empty")) {
        for (int i = 0; i < 600; i++) dm_ipf_frame(0);
        assert(clocks == 0 && counts == 0);
    } else if (!strcmp(argv[1], "capacity")) {
        char names[49][16];
        for (int i = 0; i < 49; i++) {
            snprintf(names[i], sizeof names[i], "pump%d", i);
            DM_PROF(0, names[i], ++statements);
        }
        for (int i = 0; i < 600; i++) dm_ipf_frame(0);
        assert(statements == 49);
    } else {
        fault = atoi(argv[1]);
        assert(fault >= 1 && fault <= 10);
        if (fault == 7 || fault == 8) {
            const char *inner = fault == 7 ? "inner" : "outer";
            DM_PROF(0, "outer", DM_PROF(0, inner, ++statements));
            for (int i = 0; i < 600; i++) dm_ipf_frame(0);
            assert(statements == 1 && clocks == 4);
            return 0;
        }
        for (int i = 0; i < 1200; i++) pump(0);
        assert(statements == 2400 && clocks == 4800);
    }
    return 0;
}
