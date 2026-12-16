// Synthetic TACT reservation and fallback tests; no game files are used.
#include <assert.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

static _Atomic int alloc_calls, fail_alloc_call;
static void *test_malloc(size_t n) {
    int call = atomic_fetch_add(&alloc_calls, 1) + 1;
    if (call == atomic_load(&fail_alloc_call)) return NULL;
    return malloc(n);
}
#define malloc test_malloc
#include "../hle_tact.c"
#undef malloc

enum { COUNT = 3, OUTPUT = 256 };
static uint8_t plain[COUNT][OUTPUT], compressed[COUNT][512];
static uLongf compressed_len[COUNT];
static pf_ent entries[COUNT];
static uint32_t indices[COUNT];
static int fake_fd;
static _Atomic int reads[COUNT], block_read[COUNT], fail_read[COUNT], corrupt_read[COUNT];
static _Atomic int block_offer, offer_entered, completed[COUNT];
static _Atomic int foreground_done;

uint64_t now_ns(void) {
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec;
}
void dm_prof_add(int id, uint64_t ns, uint64_t bytes) { (void)id; (void)ns; (void)bytes; }
uint32_t thr_cur_handle(void) { return 1; }
void granny_finish(const char *why) { (void)why; }
void granny_offer(const uint8_t *d, size_t n) {
    (void)d; (void)n; atomic_store(&offer_entered, 1);
    while (atomic_load(&block_offer)) usleep(1000);
}
ssize_t dm_data_pread(int fd, void *buf, size_t n, off_t off) {
    (void)fd; assert(off >= 0 && off < COUNT);
    int i = (int)off;
    atomic_fetch_add(&reads[i], 1);
    while (atomic_load(&block_read[i])) usleep(1000);
    if (atomic_load(&fail_read[i])) return -1;
    assert(n == compressed_len[i]);
    memcpy(buf, compressed[i], n);
    if (atomic_load(&corrupt_read[i])) memset(buf, 0, n);
    return (ssize_t)n;
}

static void wait_atomic(_Atomic int *p, int value) {
    for (int i = 0; i < 5000; i++) {
        if (atomic_load(p) == value) return;
        usleep(1000);
    }
    fprintf(stderr, "timeout waiting for %p to become %d (got %d)\n",
            (void *)p, value, atomic_load(p));
    abort();
}
static void wait_selected(unsigned count) {
    for (int i = 0; i < 5000; i++) {
        pthread_mutex_lock(&g_pfl);
        unsigned selected = g_ps[0].next;
        pthread_mutex_unlock(&g_pfl);
        if (selected == count) return;
        usleep(1000);
    }
    fprintf(stderr, "timeout waiting for %u selected entries\n", count);
    abort();
}
static void *run_worker(void *arg) {
    int i = (int)(intptr_t)arg;
    pf_worker(NULL);
    atomic_store(&completed[i], 1);
    return NULL;
}
static pthread_t start_worker(int i) {
    pthread_t t; assert(!pthread_create(&t, NULL, run_worker, (void *)(intptr_t)i)); return t;
}
static void join_worker(pthread_t t, int i) {
    wait_atomic(&completed[i], 1); assert(!pthread_join(t, NULL));
}
static void setup(unsigned count, int64_t cap) {
    memset(entries, 0, sizeof entries);
    memset(g_ps, 0, sizeof g_ps);
    memset(g_pfh, 0, sizeof g_pfh);
    g_pf = entries; g_npf = count; g_nps = 1; g_pffd = &fake_fd;
    g_ps[0].ix = indices; g_ps[0].n = count;
    g_pfcap = cap; g_pflag = UINT32_MAX / 2;
    atomic_store(&g_pfout, 0); atomic_store(&g_pfpeak, 0); atomic_store(&g_pfstop, 0);
    atomic_store(&g_pfhit, 0); atomic_store(&g_pfwait, 0); atomic_store(&g_pfmiss, 0);
    atomic_store(&g_pfdrop, 0); atomic_store(&g_pfdone, 0); atomic_store(&g_pfwait_ns, 0);
    atomic_store(&alloc_calls, 0); atomic_store(&fail_alloc_call, 0);
    atomic_store(&block_offer, 0); atomic_store(&offer_entered, 0);
    atomic_store(&foreground_done, 0);
    for (unsigned i = 0; i < COUNT; i++) {
        atomic_store(&reads[i], 0); atomic_store(&block_read[i], 0);
        atomic_store(&fail_read[i], 0); atomic_store(&corrupt_read[i], 0);
        atomic_store(&completed[i], 0);
        indices[i] = i;
        entries[i].off = i; entries[i].n = (uint32_t)compressed_len[i]; entries[i].dl = OUTPUT;
        entries[i].pos = i; memcpy(entries[i].key, compressed[i], 16);
        if (i < count) {
            unsigned h = pf_hash(entries[i].key, entries[i].n);
            entries[i].next = g_pfh[h]; g_pfh[h] = i + 1;
        }
    }
}
static int64_t cost(int i) { return (int64_t)compressed_len[i] + OUTPUT; }
static void decode_and_check(int i) {
    uint8_t out[OUTPUT] = {0};
    uint64_t r[7] = {(uint64_t)out, OUTPUT, (uint64_t)compressed[i], compressed_len[i], 0, 0, 0};
    assert(tact_decode_zlib(r) == 0);
    assert(!memcmp(out, plain[i], OUTPUT));
}
static void take_and_check(int i) {
    uint8_t out[OUTPUT]; size_t got = 0;
    assert(pf_take(compressed[i], (uint32_t)compressed_len[i], out, sizeof out, &got));
    assert(got == OUTPUT && !memcmp(out, plain[i], OUTPUT));
}
static void *foreground_decode(void *arg) {
    decode_and_check((int)(intptr_t)arg);
    atomic_store(&foreground_done, 1);
    return NULL;
}

// Two workers contend for a single-block cap. A foreground miss invalidates
// the second EMPTY entry and must wake its waiting worker, then decode normally.
static void test_contention_and_fallback(void) {
    setup(2, cost(0) > cost(1) ? cost(0) : cost(1));
    atomic_store(&block_read[0], 1);
    pthread_t a = start_worker(0);
    wait_atomic(&reads[0], 1);
    assert(atomic_load(&g_pfout) == cost(0));
    pthread_t b = start_worker(1);
    wait_selected(2);
    assert(atomic_load(&reads[1]) == 0);
    assert(atomic_load(&entries[1].st) == PF_EMPTY);
    decode_and_check(1);
    join_worker(b, 1);
    assert(atomic_load(&g_pfout) == cost(0));
    atomic_store(&block_read[0], 0);
    join_worker(a, 0);
    assert(atomic_load(&entries[0].st) == PF_READY);
    take_and_check(0);
    assert(atomic_load(&g_pfout) == 0);
    assert(atomic_load(&g_pfpeak) == cost(0));
}
// Oversized blocks still make progress, but never overlap another reservation.
static void test_oversized_progress(void) {
    setup(2, 1);
    atomic_store(&block_read[0], 1);
    pthread_t a = start_worker(0); wait_atomic(&reads[0], 1);
    pthread_t b = start_worker(1); wait_selected(2);
    assert(!atomic_load(&reads[1]));
    atomic_store(&block_read[0], 0);
    wait_atomic(&entries[0].st, PF_READY);
    assert(!atomic_load(&reads[1]));
    take_and_check(0);
    join_worker(a, 0);
    join_worker(b, 1);
    assert(atomic_load(&reads[1]) == 1);
    assert(atomic_load(&g_pfout) == cost(1));
    take_and_check(1);
    assert(atomic_load(&g_pfout) == 0);
}
// Reservations may overlap when their combined sizes fit exactly.
static void test_parallel_within_cap(void) {
    setup(2, cost(0) + cost(1));
    atomic_store(&block_read[0], 1); atomic_store(&block_read[1], 1);
    pthread_t a = start_worker(0); wait_atomic(&reads[0], 1);
    pthread_t b = start_worker(1); wait_atomic(&reads[1], 1);
    assert(atomic_load(&g_pfout) == cost(0) + cost(1));
    assert(atomic_load(&g_pfpeak) == cost(0) + cost(1));
    atomic_store(&block_read[1], 0);
    wait_atomic(&entries[1].st, PF_READY);
    take_and_check(1);
    assert(atomic_load(&g_pfout) == cost(0));
    atomic_store(&block_read[0], 0);
    join_worker(a, 0); join_worker(b, 1);
    take_and_check(0);
    assert(atomic_load(&g_pfout) == 0);
}
// A mismatching body with the same prefix cannot consume a READY entry.
static void test_mismatch_fallback(void) {
    setup(1, cost(0));
    pthread_t a = start_worker(0); join_worker(a, 0);
    uint8_t input[512], out[OUTPUT];
    memcpy(input, compressed[0], compressed_len[0]);
    input[compressed_len[0] - 1] ^= 1;
    uint64_t r[7] = {(uint64_t)out, OUTPUT, (uint64_t)input, compressed_len[0], 0, 0, 0};
    assert(tact_decode_zlib(r) == 1);
    assert(atomic_load(&g_pfout) == cost(0));
    take_and_check(0);
    assert(atomic_load(&g_pfout) == 0);
}
static void test_lag_eviction(void) {
    setup(2, cost(0) + cost(1));
    pthread_t a = start_worker(0); join_worker(a, 0);
    assert(atomic_load(&g_pfout) == cost(0) + cost(1));
    g_pflag = 0;
    take_and_check(1);
    assert(atomic_load(&entries[0].st) == PF_GONE);
    assert(atomic_load(&g_pfdrop) == 1);
    assert(atomic_load(&g_pfout) == 0);
    decode_and_check(0);
}
// Each failure returns the reservation and leaves the original decode usable.
static void test_failure(int which) {
    setup(1, cost(0));
    if (which == 0) atomic_store(&fail_read[0], 1);
    if (which == 1) atomic_store(&corrupt_read[0], 1);
    if (which == 2 || which == 3) atomic_store(&fail_alloc_call, which - 1);
    pthread_t a = start_worker(0); join_worker(a, 0);
    assert(atomic_load(&entries[0].st) == PF_GONE);
    assert(atomic_load(&g_pfout) == 0);
    assert(atomic_load(&g_pfpeak) == cost(0));
    decode_and_check(0);
}
static void test_failure_wakes_worker(void) {
    setup(2, cost(0) > cost(1) ? cost(0) : cost(1));
    atomic_store(&block_read[0], 1); atomic_store(&fail_read[0], 1);
    pthread_t a = start_worker(0); wait_atomic(&reads[0], 1);
    pthread_t b = start_worker(1); wait_selected(2);
    assert(!atomic_load(&reads[1]));
    atomic_store(&block_read[0], 0);
    join_worker(a, 0); join_worker(b, 1);
    assert(atomic_load(&entries[0].st) == PF_GONE);
    assert(atomic_load(&g_pfout) == cost(1));
    take_and_check(1);
    assert(atomic_load(&g_pfout) == 0);
    decode_and_check(0);
}
// Stop with one READY block, one in granny_offer, and a third waiting for budget.
// The READY reservation is freed immediately; the in-flight one stays live until
// the worker disposes it. A foreground waiter must fall back after that release.
static void test_finish_in_flight(void) {
    setup(3, cost(0) + cost(1));
    atomic_store(&block_read[1], 1);
    pthread_t a = start_worker(0);
    wait_atomic(&entries[0].st, PF_READY); wait_atomic(&reads[1], 1);
    atomic_store(&offer_entered, 0);
    atomic_store(&block_offer, 1);
    atomic_store(&block_read[1], 0);
    wait_atomic(&offer_entered, 1);
    pthread_t b = start_worker(1); wait_selected(3);
    assert(!atomic_load(&reads[2]));
    pthread_t fg; assert(!pthread_create(&fg, NULL, foreground_decode, (void *)(intptr_t)1));
    for (int i = 0; i < 5000 && !atomic_load(&g_pfwait); i++) usleep(1000);
    assert(atomic_load(&g_pfwait) == 1);
    tact_prefetch_finish();
    join_worker(b, 1);
    assert(atomic_load(&entries[0].st) == PF_GONE);
    assert(atomic_load(&g_pfout) == cost(1));
    atomic_store(&block_offer, 0);
    join_worker(a, 0);
    wait_atomic(&foreground_done, 1); assert(!pthread_join(fg, NULL));
    assert(atomic_load(&g_pfout) == 0);
    assert(atomic_load(&entries[1].st) == PF_GONE);
    decode_and_check(0);
    decode_and_check(1);
    decode_and_check(2);
}
static void test_invalid_cap(const char *input) {
    int fds[2]; assert(!pipe(fds));
    pid_t pid = fork(); assert(pid >= 0);
    if (!pid) {
        struct rlimit no_core = {0, 0}; assert(!setrlimit(RLIMIT_CORE, &no_core));
        close(fds[0]); assert(dup2(fds[1], STDERR_FILENO) == STDERR_FILENO); close(fds[1]);
        (void)pf_cap_mb(input);
        _exit(0);
    }
    close(fds[1]);
    char msg[512]; size_t used = 0; ssize_t n;
    while (used < sizeof msg - 1 && (n = read(fds[0], msg + used, sizeof msg - 1 - used)) > 0) used += (size_t)n;
    msg[used] = 0; close(fds[0]);
    int status; assert(waitpid(pid, &status, 0) == pid);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    assert(strstr(msg, "FATAL DM_TACT_PREFETCH_MB: expected an integer"));
}
static _Atomic int chk_calls, chk_stop;
static void *record_blocks(void *arg) {
    (void)arg;
    while (!atomic_load(&chk_stop)) {
        chk_log(compressed[0], (uint32_t)compressed_len[0], plain[0], OUTPUT);
        atomic_fetch_add(&chk_calls, 1);
    }
    return NULL;
}
static void test_recording_stop(void) {
    g_chk = tmpfile(); assert(g_chk);
    atomic_store(&g_chk_active, 1);
    int fd = dup(fileno(g_chk)); assert(fd >= 0);
    atomic_store(&chk_calls, 0); atomic_store(&chk_stop, 0);
    pthread_t workers[2];
    for (int i = 0; i < 2; i++) assert(!pthread_create(&workers[i], NULL, record_blocks, NULL));
    for (int i = 0; i < 5000 && atomic_load(&chk_calls) < 100; i++) usleep(1000);
    assert(atomic_load(&chk_calls) >= 100);
    chk_on_uimsg("", "OpenPanel", "MainMenuButtonRibbon");
    struct stat before, after;
    assert(!fstat(fd, &before) && before.st_size > 0);
    int calls_at_close = atomic_load(&chk_calls);
    for (int i = 0; i < 5000 && atomic_load(&chk_calls) < calls_at_close + 100; i++) usleep(1000);
    assert(atomic_load(&chk_calls) >= calls_at_close + 100);
    atomic_store(&chk_stop, 1);
    for (int i = 0; i < 2; i++) assert(!pthread_join(workers[i], NULL));
    assert(!fstat(fd, &after) && before.st_size == after.st_size);
    close(fd);
}
int main(void) {
    assert(pf_cap_mb(NULL) == 256LL * 1024 * 1024);
    assert(pf_cap_mb("1") == 1024 * 1024);
    assert(pf_cap_mb("0") == 0 && pf_cap_mb("  +1 \t") == 1024 * 1024);
    assert(pf_cap_mb("8796093022207") == (INT64_MAX >> 20) * (1LL << 20));
    const char *invalid[] = {"", "  ", "invalid", "1MiB", "1.5", "-1", "8796093022208",
                             "999999999999999999999999", "-999999999999999999999999"};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; i++) test_invalid_cap(invalid[i]);
    for (int i = 0; i < COUNT; i++) {
        for (int j = 0; j < OUTPUT; j++) plain[i][j] = (uint8_t)(j * (i + 3) + i * 31);
        compressed_len[i] = sizeof compressed[i];
        assert(compress2(compressed[i], &compressed_len[i], plain[i], OUTPUT, Z_BEST_SPEED) == Z_OK);
        assert(compressed_len[i] >= 16);
    }
    test_contention_and_fallback();
    test_oversized_progress();
    test_parallel_within_cap();
    test_mismatch_fallback();
    test_lag_eviction();
    for (int i = 0; i < 4; i++) test_failure(i);
    test_failure_wakes_worker();
    test_finish_in_flight();
    test_recording_stop();
    puts("TACT reservation and fallback tests passed");
    return 0;
}
