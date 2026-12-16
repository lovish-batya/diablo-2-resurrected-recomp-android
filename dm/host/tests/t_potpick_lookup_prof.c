#include <assert.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../dm_prof.h"

void dm_potpick_step(uint8_t *);

static uint8_t base_storage, dead_player[32];
static uint8_t *const base = &base_storage;
static uint32_t slot;
static int sequence, clocks, instructions, fault;
static int pickup_enabled, pickup_due, zero_result;

static uint64_t lookup(uint32_t arg) {
    if (sequence == 0) {
        assert(arg == 10 && errno == E2BIG);
        sequence = 1; errno = EDOM; return zero_result ? 0 : 111;
    }
    if (sequence == 3) {
        assert(arg == 20 && errno == EDOM);
        sequence = 4; errno = EILSEQ; return zero_result ? 0 : 222;
    }
    assert(sequence == 6 && pickup_enabled && pickup_due);
    assert(arg == 30 && errno == ECHILD);
    sequence = 7; errno = ERANGE;
    return zero_result ? 0 : (uint64_t)(uintptr_t)dead_player;
}

uint64_t dm_ga(uint64_t off) {
    uintptr_t target;
    if (off == 0x45f9d0) target = (uintptr_t)lookup;
    else { assert(off == 0x2d20e4c); target = (uintptr_t)&slot; }
    return (uint64_t)(target - (uintptr_t)base);
}
void dm_lootfilter_pump(uint8_t *b, uint64_t pl) {
    assert(b == base && pl == (zero_result ? 0 : 111) && sequence == 1 && errno == EDOM);
    sequence = 2; slot = 15;
}
void dm_lootfilter_test_dump(uint8_t *b) {
    assert(b == base && sequence == 2 && slot == 15 && errno == EDOM);
    sequence = 3; slot = 20;
}
void dm_autobuff_test_drop(uint64_t pl) {
    assert(pl == (zero_result ? 0 : 222) && sequence == 4 && errno == EILSEQ);
    sequence = 5; slot = 25;
}
void dm_autobuff_pump(uint8_t *b, uint64_t pl) {
    assert(b == base && pl == (zero_result ? 0 : 222) && sequence == 5 && slot == 25 && errno == EILSEQ);
    sequence = 6; slot = 30; errno = ECHILD;
}
int dm_lootfilter_hidden(uint8_t *b, uint64_t item) { (void)b; (void)item; abort(); }
int dm_custom_get(const char *key) { (void)key; abort(); }
uint64_t dm_guest_frame(void) { return pickup_due ? 100 : 0; }
uint32_t dm_cur_tick(void) { return 1; }

int dm_test_clock(clockid_t id, struct timespec *ts) {
    assert(id == CLOCK_THREAD_CPUTIME_ID);
    int n = ++clocks;
    errno = EINVAL;
    if (fault && n == fault) return -1;
    ts->tv_sec = n / 1000000;
    ts->tv_nsec = (n % 1000000) * 1000;
    return 0;
}
int dm_test_selfcounts(int type, void *buf, size_t n) {
    assert(type == 1 && n == 2 * sizeof(uint64_t));
    uint64_t *v = buf; v[0] = (uint64_t)++instructions * 1000; v[1] = 0;
    errno = EINVAL;
    return 0;
}

static void run_one(void) {
    sequence = 0; slot = 10;
    DM_PROF(0, "w.potpick", {
        errno = E2BIG;
        dm_potpick_step(base);
        assert(sequence == (pickup_enabled && pickup_due ? 7 : 6));
        assert(errno == (pickup_enabled && pickup_due ? ERANGE : ECHILD));
    });
    dm_ipf_frame(0);
}

int main(int argc, char **argv) {
    assert(argc == 2 || argc == 3);
    pickup_enabled = strcmp(argv[1], "disabled-pickup") != 0;
    pickup_due = strcmp(argv[1], "not-due") != 0;
    if (!strcmp(argv[1], "fault-start")) fault = 2;
    else if (!strcmp(argv[1], "fault-end")) fault = 3;
    zero_result = !strcmp(argv[1], "zero");
    /* A null base must not look up a player or enter the profiler. */
    errno = E2BIG; dm_potpick_step(NULL);
    assert(sequence == 0 && clocks == 0 && instructions == 0 && errno == E2BIG);
    int loops = argc == 3 ? atoi(argv[2]) : (fault ? 1200 : 600);
    assert(loops > 0);
    for (int i = 0; i < loops; i++) {
        if (!strcmp(argv[1], "one-pick")) pickup_due = i == 0;
        run_one();
    }
    if (!strcmp(argv[1], "off")) assert(clocks == 0 && instructions == 0);
    return 0;
}
