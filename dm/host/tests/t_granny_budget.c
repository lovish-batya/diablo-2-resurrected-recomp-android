// Host-only Granny budget and ownership tests. Uses a synthetic decoder.
#include <assert.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <pthread.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>

static _Atomic int alloc_calls, fail_call, block_call, alloc_blocked, unblock_alloc;
static int allocation_fails(void) {
    int n = atomic_fetch_add(&alloc_calls, 1) + 1;
    if (n == atomic_load(&block_call)) {
        atomic_store(&alloc_blocked, 1);
        while (!atomic_load(&unblock_alloc)) usleep(1000);
    }
    return n == atomic_load(&fail_call);
}
static void *test_malloc(size_t n) { return allocation_fails() ? NULL : malloc(n); }
static void *test_calloc(size_t n, size_t m) { return allocation_fails() ? NULL : calloc(n, m); }
static void *test_aligned_alloc(size_t a, size_t n) { return allocation_fails() ? NULL : aligned_alloc(a, n); }
static __thread int worker_thread, worker_frees;
static _Atomic int block_worker_free, worker_free_blocked, release_worker_free;
static _Atomic uintptr_t block_free_pointer;
static _Atomic int pointer_free_blocked, release_pointer_free;
static void test_free(void *p) {
    if (!p) return;
    if (worker_thread && ++worker_frees == atomic_load(&block_worker_free)) {
        atomic_store(&worker_free_blocked, 1);
        while (!atomic_load(&release_worker_free)) usleep(1000);
    }
    if ((uintptr_t)p == atomic_load(&block_free_pointer)) {
        atomic_store(&pointer_free_blocked, 1);
        while (!atomic_load(&release_pointer_free)) usleep(1000);
    }
    free(p);
}
static _Atomic int fail_owner_key;
static int test_setspecific(pthread_key_t key, const void *value) {
    if (value && atomic_load(&fail_owner_key)) return ENOMEM;
    return pthread_setspecific(key, value);
}
#define malloc test_malloc
#define calloc test_calloc
#define aligned_alloc test_aligned_alloc
#define free test_free
#define pthread_setspecific test_setspecific
#include "../hle_granny.c"
#undef malloc
#undef calloc
#undef aligned_alloc
#undef free
#undef pthread_setspecific

module_t g_mod[MAX_MOD];
int g_nmod;
uint64_t dm_ga(uint64_t a) { return a; }
uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + t.tv_nsec; }
uint64_t dm_prof_ribbon_ns(void) { return 0; }
uint32_t thr_cur_handle(void) { return 1; }

static _Atomic int block_decoder, decoder_entered, release_decoder, fail_decoder;
static void fake_init(uint64_t a, uint64_t b) { (void)a; (void)b; }
static uint64_t fake_decode(uint64_t c, uint64_t p, uint64_t n) {
    if (worker_thread && atomic_load(&block_decoder)) {
        atomic_fetch_add(&decoder_entered, 1);
        while (!atomic_load(&release_decoder)) usleep(1000);
    }
    if (worker_thread && atomic_load(&fail_decoder)) return 0;
    uint8_t *ctx = (uint8_t *)c; uint64_t pos, end, used;
    memcpy(&pos, ctx + 8, 8); memcpy(&end, ctx + 24, 8); memcpy(&used, ctx + 0x80, 8);
    if (pos > end || n > end - pos) return 0;
    memcpy((void *)pos, (void *)p, n); pos += n; used += n;
    memcpy(ctx + 8, &pos, 8); memcpy(ctx + 0x80, &used, 8);
    return 1;
}
static void fake_functions_once(void) { g_dec = fake_decode; g_init = fake_init; }
static void fake_setup_once(void) {
    fake_functions_once();
    assert(!pthread_key_create(&g_owner_key, gs_owner_destroy));
}
static void wait_for(_Atomic int *p) {
    for (int i = 0; i < 5000 && !atomic_load(p); i++) usleep(1000);
    assert(atomic_load(p));
}
static void wait_count(_Atomic uint32_t *p) {
    for (int i = 0; i < 5000 && !atomic_load(p); i++) usleep(1000);
    assert(atomic_load(p));
}
static void *worker_main(void *p) { (void)p; worker_thread = 1; return g_worker(NULL); }
static pthread_t worker_start(void) { pthread_t t; assert(!pthread_create(&t, NULL, worker_main, NULL)); return t; }
static void stop_worker(pthread_t t) { granny_finish("test"); assert(!pthread_join(t, NULL)); }
static int64_t cost(uint32_t clen, uint32_t dlen) {
    return (int64_t)sizeof(gseg) + clen + 2 * ((int64_t)(dlen ? dlen : 1) + ((G_CTX + 63) & ~63u)) + G_CTX / 8 + 1;
}
static int64_t retained_cost(uint32_t clen, uint32_t dlen) {
    return cost(clen, dlen) - (dlen ? dlen : 1) - ((G_CTX + 63) & ~63u);
}
static void reset(int64_t cap) {
    assert(!atomic_load(&g_gout));
    for (unsigned i = 0; i < (1u << GH_BITS); i++) assert(!g_gh[i]);
    assert(!g_qhead);
    g_qtail = &g_qhead; g_gmode = 1; g_gcap = cap; g_gself = 0;
    atomic_store(&g_gstop, 0); atomic_store(&g_gpeak, 0);
    atomic_store(&g_nseg, 0); atomic_store(&g_ndone, 0); atomic_store(&g_nfail, 0); atomic_store(&g_nbudget, 0);
    atomic_store(&g_hit, 0); atomic_store(&g_wait, 0); atomic_store(&g_miss, 0); atomic_store(&g_claim, 0);
    atomic_store(&g_fallback, 0); atomic_store(&g_vok, 0); atomic_store(&g_vbad, 0);
    atomic_store(&alloc_calls, 0); atomic_store(&fail_call, 0); atomic_store(&block_call, 0);
    atomic_store(&alloc_blocked, 0); atomic_store(&unblock_alloc, 0);
    atomic_store(&block_decoder, 0); atomic_store(&decoder_entered, 0); atomic_store(&release_decoder, 0); atomic_store(&fail_decoder, 0);
    atomic_store(&fail_owner_key, 0);
    atomic_store(&block_worker_free, 0); atomic_store(&worker_free_blocked, 0); atomic_store(&release_worker_free, 0);
    atomic_store(&block_free_pointer, 0); atomic_store(&pointer_free_blocked, 0); atomic_store(&release_pointer_free, 0);
}
static void ctx_init(uint8_t *ctx, uint8_t *out, uint32_t n) {
    memset(ctx, 0x7a, G_CTX); uint64_t o = (uint64_t)out, end = o + n, one = 0x100000001ull, z = 0;
    memcpy(ctx, &o, 8); memcpy(ctx + 8, &o, 8); memcpy(ctx + 16, &o, 8); memcpy(ctx + 24, &end, 8);
    for (int i = 0; i < 4; i++) memcpy(ctx + 0x20 + 8 * i, &one, 8);
    uint32_t v = 1; memcpy(ctx + 0x40, &v, 4); v = 0xfac688; memcpy(ctx + 0x44, &v, 4);
    uint64_t v48 = 0x0001000000000001ull; memcpy(ctx + 0x48, &v48, 8);
    v = 0x10000; memcpy(ctx + 0x50, &v, 4); memcpy(ctx + 0x58, &z, 8); memcpy(ctx + 0x80, &z, 8);
}
static void test_pending(void) {
    uint8_t in[4] = {1, 2, 3, 4}; int64_t c = cost(sizeof in, sizeof in);
    reset(c); g_add(in, sizeof in, 0, sizeof in, sizeof in); assert(atomic_load(&g_gout) == c);
    g_add(in, sizeof in, 0, sizeof in, sizeof in); assert(atomic_load(&g_nbudget) == 1);
    assert(!g_lookup(sizeof in, in, sizeof in)); assert(!atomic_load(&g_gout)); assert(!g_qhead);
    g_add(in, sizeof in, 0, sizeof in, sizeof in); granny_finish("pending");
    assert(!atomic_load(&g_gout)); assert(!g_qhead);
    reset(c - 1); g_add(in, sizeof in, 0, sizeof in, sizeof in);
    assert(!atomic_load(&g_gout) && atomic_load(&g_nbudget) == 1); granny_finish("oversized");
    reset(0); g_add(in, sizeof in, 0, sizeof in, sizeof in);
    assert(!atomic_load(&g_gout) && atomic_load(&g_nbudget) == 1); granny_finish("zero budget");
}
static void test_busy_foreground(void) {
    uint8_t in[4] = {1, 2, 3, 4}, out[4] = {0}, ctx[G_CTX]; uint64_t regs[3];
    int64_t c = cost(sizeof in, sizeof in); reset(c);
    atomic_store(&block_decoder, 1); g_add(in, sizeof in, 0, sizeof in, sizeof in);
    pthread_t t = worker_start(); wait_for(&decoder_entered);
    ctx_init(ctx, out, sizeof out); regs[0] = (uint64_t)ctx; regs[1] = (uint64_t)in; regs[2] = sizeof in;
    assert(g_chunk(regs, sizeof in, 0) == 1); assert(!memcmp(in, out, sizeof in)); assert(atomic_load(&g_wait) == 1);
    g_add(in, sizeof in, 0, sizeof in, sizeof in); assert(atomic_load(&g_nbudget) == 1);
    assert(!pthread_cancel(t)); // worker defers cancellation and relinquishes its BUSY reservation on stop
    granny_finish("busy"); assert(atomic_load(&g_gout) == c);
    atomic_store(&release_decoder, 1); assert(!pthread_join(t, NULL)); assert(!atomic_load(&g_gout));
}
static void test_two_busy_workers(void) {
    uint8_t in[4] = {1, 2, 3, 4}; int64_t c = cost(4, 4); reset(2 * c);
    g_gself = 1; atomic_store(&block_decoder, 1);
    for (int i = 0; i < 4; i++) g_add(in, 4, 0, 4, 4);
    assert(atomic_load(&g_gout) == 2 * c && atomic_load(&g_nbudget) == 2);
    pthread_t a = worker_start(), b = worker_start();
    for (int i = 0; i < 5000 && atomic_load(&decoder_entered) < 2; i++) usleep(1000);
    assert(atomic_load(&decoder_entered) >= 2); assert(atomic_load(&g_gpeak) == 2 * c);
    granny_finish("two busy workers"); assert(atomic_load(&g_gout) == 2 * c);
    atomic_store(&release_decoder, 1); assert(!pthread_join(a, NULL)); assert(!pthread_join(b, NULL));
    assert(!atomic_load(&g_gout));
}
static void test_offer_parser(void) {
    uint8_t file[256] = {0}; uint32_t off = 0x20, nsec = 1, fields[11] = {0};
    memcpy(file, "\xe5\x9b\x49\x5e", 4); memcpy(file + 0x2c, &off, 4); memcpy(file + 0x30, &nsec, 4);
    fields[0] = 4; fields[1] = 0x80; fields[2] = 4; fields[3] = 4;
    fields[7] = 0x90; fields[8] = UINT32_MAX; fields[9] = 0x94; fields[10] = UINT32_MAX;
    memcpy(file + 0x40, fields, sizeof fields);
    uint32_t len = 4; memcpy(file + 0x90, &len, 4); memcpy(file + 0x94, &len, 4);
    reset(cost(4, 4) * 4);
    g_gmode = 0; granny_offer(file, sizeof file); assert(!g_qhead);
    g_gmode = 1; granny_offer(file, sizeof file);
    assert(atomic_load(&g_nseg) == 1 && atomic_load(&g_gout) == cost(4, 4));
    granny_finish("parser"); assert(!atomic_load(&g_gout));
}
static void run_chunks(int mode, int mismatch) {
    enum { N = G_CHUNK + 3 };
    uint8_t in[N], actual[N], expected[N], ctx[G_CTX], ref[G_CTX], last[3];
    for (int i = 0; i < N; i++) in[i] = (uint8_t)(i * 13);
    memcpy(last, in + G_CHUNK, 3); if (mismatch) last[1] ^= 0x55;
    reset(cost(N, N)); g_gmode = mode; g_add(in, N, 0, N, N); pthread_t t = worker_start(); wait_count(&g_ndone);
    ctx_init(ctx, actual, N); ctx_init(ref, expected, N);
    assert(fake_decode((uint64_t)ref, (uint64_t)in, G_CHUNK));
    assert(fake_decode((uint64_t)ref, (uint64_t)last, 3));
    uint64_t r[3] = {(uint64_t)ctx, (uint64_t)in, G_CHUNK}; assert(g_chunk(r, N, 0) == 1);
    r[1] = (uint64_t)last; r[2] = 3; assert(g_chunk(r, N, G_CHUNK) == 1);
    assert(!memcmp(actual, expected, N));
    for (int i = 0; i < 4; i++) {
        uint64_t a, b; memcpy(&a, ctx + i * 8, 8); memcpy(&b, ref + i * 8, 8);
        assert(a - (uint64_t)actual == b - (uint64_t)expected);
    }
    assert(!memcmp(ctx + 0x20, ref + 0x20, G_CTX - 0x20));
    if (mismatch) assert(atomic_load(&g_fallback) == 1);
    else if (mode == 2) assert(atomic_load(&g_vok) == 1 && !atomic_load(&g_vbad));
    else assert(atomic_load(&g_hit) == 1);
    stop_worker(t); assert(!atomic_load(&g_gout));
}
static _Atomic int claimed, allow_exit;
static _Atomic uintptr_t claimed_pointer;
static void *claim_thread(void *arg) {
    uint8_t *in = arg; gseg *s = g_lookup(4, in, 4); assert(s);
    atomic_store(&claimed_pointer, (uintptr_t)s);
    atomic_store(&claimed, 1); while (!atomic_load(&allow_exit)) usleep(1000);
    return NULL; // pthread-key destructor owns and frees the candidate
}
static void test_claim_shutdown(int cancel) {
    uint8_t in[4] = {1, 2, 3, 4}; int64_t c = cost(4, 4); reset(c);
    g_add(in, 4, 0, 4, 4); pthread_t worker = worker_start(); wait_count(&g_ndone);
    atomic_store(&claimed, 0); atomic_store(&allow_exit, 0);
    pthread_t owner; assert(!pthread_create(&owner, NULL, claim_thread, in)); wait_for(&claimed);
    granny_finish("claimed"); assert(atomic_load(&g_gout) == retained_cost(4, 4));
    assert(!pthread_join(worker, NULL));
    if (cancel) assert(!pthread_cancel(owner)); else atomic_store(&allow_exit, 1);
    void *result; assert(!pthread_join(owner, &result)); if (cancel) assert(result == PTHREAD_CANCELED);
    assert(!atomic_load(&g_gout));
}
static void test_claim_release_after_shutdown(void) {
    enum { N = G_CHUNK + 3 };
    uint8_t in[N], out[N], ctx[G_CTX]; memset(in, 42, sizeof in); int64_t c = cost(N, N); reset(c);
    g_add(in, N, 0, N, N); pthread_t worker = worker_start(); wait_count(&g_ndone);
    ctx_init(ctx, out, N); uint64_t regs[3] = {(uint64_t)ctx, (uint64_t)in, G_CHUNK};
    assert(g_chunk(regs, N, 0) == 1 && t_g.c);
    granny_finish("foreground claim"); assert(atomic_load(&g_gout) == retained_cost(N, N));
    regs[1] = (uint64_t)(in + G_CHUNK); regs[2] = 3;
    assert(g_chunk(regs, N, G_CHUNK) == 1 && !t_g.c); assert(!memcmp(in, out, N));
    assert(!pthread_join(worker, NULL)); assert(!atomic_load(&g_gout));
}
static void *deferred_thread(void *arg) {
    enum { N = G_CHUNK + 3 }; uint8_t *in = arg, out[N], ctx[G_CTX];
    ctx_init(ctx, out, N); uint64_t regs[3] = {(uint64_t)ctx, (uint64_t)in, G_CHUNK};
    assert(g_chunk(regs, N, 0) == 1 && t_g.c);
    atomic_store(&claimed, 1); while (!atomic_load(&allow_exit)) usleep(1000);
    return NULL;
}
static void test_deferred_cancellation(void) {
    enum { N = G_CHUNK + 3 }; uint8_t in[N]; memset(in, 23, sizeof in);
    int64_t c = cost(N, N); reset(c); g_add(in, N, 0, N, N);
    pthread_t worker = worker_start(); wait_count(&g_ndone);
    atomic_store(&claimed, 0); atomic_store(&allow_exit, 0);
    pthread_t owner; assert(!pthread_create(&owner, NULL, deferred_thread, in)); wait_for(&claimed);
    granny_finish("deferred cancellation"); assert(atomic_load(&g_gout) == retained_cost(N, N));
    assert(!pthread_cancel(owner)); void *result; assert(!pthread_join(owner, &result)); assert(result == PTHREAD_CANCELED);
    assert(!pthread_join(worker, NULL)); assert(!atomic_load(&g_gout));
}
static void *offer_thread(void *p) { uint8_t *in = p; g_add(in, 4, 0, 4, 4); return NULL; }
// A free is blocked BEFORE the real allocator receives the pointer. Neither
// the output free nor the context free may expose staging headroom early.
static void test_retained_transition(int selftest, int free_number, int stop) {
    uint8_t in[4] = {1, 2, 3, 4}, next[4] = {5, 6, 7, 8};
    int64_t peak = cost(4, 4), kept = retained_cost(4, 4);
    reset(peak + kept); g_gself = selftest;
    atomic_store(&block_worker_free, free_number);
    g_add(in, 4, 0, 4, 4);
    pthread_t worker = worker_start(); wait_for(&worker_free_blocked);
    assert(atomic_load(&g_gout) == peak);
    pthread_t offers[8];
    for (int i = 0; i < 8; i++) assert(!pthread_create(&offers[i], NULL, offer_thread, next));
    for (int i = 0; i < 8; i++) assert(!pthread_join(offers[i], NULL));
    assert(atomic_load(&g_nseg) == 1 && atomic_load(&g_nbudget) == 8);
    if (stop) {
        granny_finish("stop before temporary free");
        assert(atomic_load(&g_gout) == peak);
    }
    atomic_store(&release_worker_free, 1);
    if (stop) {
        assert(!pthread_join(worker, NULL)); assert(!atomic_load(&g_gout));
        return;
    }
    wait_count(&g_ndone); assert(atomic_load(&g_gout) == kept);
    // Exactly one new peak reservation fits alongside the retained candidate.
    atomic_store(&block_decoder, 1);
    for (int i = 0; i < 8; i++) assert(!pthread_create(&offers[i], NULL, offer_thread, next));
    for (int i = 0; i < 8; i++) assert(!pthread_join(offers[i], NULL));
    wait_for(&decoder_entered);
    assert(atomic_load(&g_nseg) == 2 && atomic_load(&g_nbudget) == 15);
    assert(atomic_load(&g_gout) == peak + kept && atomic_load(&g_gpeak) <= g_gcap);
    gseg *s = g_lookup(4, in, 4); assert(s && s->reserved == kept);
    assert(atomic_load(&g_gout) == peak + kept);
    g_release(s); assert(atomic_load(&g_gout) == peak);
    granny_finish("reclaimed staging with busy worker"); assert(atomic_load(&g_gout) == peak);
    atomic_store(&release_decoder, 1); assert(!pthread_join(worker, NULL));
    assert(!atomic_load(&g_gout));
}
static void test_retained_owner_free(void) {
    uint8_t in[4] = {1, 2, 3, 4}; reset(cost(4, 4));
    g_add(in, 4, 0, 4, 4); pthread_t worker = worker_start(); wait_count(&g_ndone);
    atomic_store(&claimed, 0); atomic_store(&allow_exit, 0);
    pthread_t owner; assert(!pthread_create(&owner, NULL, claim_thread, in)); wait_for(&claimed);
    gseg *s = (gseg *)atomic_load(&claimed_pointer);
    // The descriptor is the LAST non-null allocation freed by gs_destroy.
    atomic_store(&block_free_pointer, (uintptr_t)s);
    atomic_store(&allow_exit, 1); wait_for(&pointer_free_blocked);
    assert(atomic_load(&g_gout) == retained_cost(4, 4));
    g_add(in, 4, 0, 4, 4); assert(atomic_load(&g_nbudget) == 1);
    atomic_store(&release_pointer_free, 1); assert(!pthread_join(owner, NULL));
    atomic_store(&block_free_pointer, 0);
    assert(!atomic_load(&g_gout));
    atomic_store(&block_decoder, 1);
    g_add(in, 4, 0, 4, 4); assert(atomic_load(&g_nseg) == 2);
    granny_finish("retained owner freed"); atomic_store(&release_decoder, 1);
    assert(!pthread_join(worker, NULL)); assert(!atomic_load(&g_gout));
}
static uint64_t no_output_decode(uint64_t c, uint64_t p, uint64_t n) {
    (void)c; (void)p; (void)n; return 1;
}
static void test_retained_capacity(void) {
    uint8_t in[4] = {1, 2, 3, 4};
    uint32_t sizes[] = {0, 32768};
    for (unsigned i = 0; i < sizeof sizes / sizeof *sizes; i++) {
        uint32_t dlen = sizes[i]; reset(cost(4, dlen));
        g_dec = dlen ? fake_decode : no_output_decode;
        g_add(in, 4, 0, 4, dlen); pthread_t worker = worker_start(); wait_count(&g_ndone);
        gseg *s = g_lookup(4, in, 4); assert(s);
        assert(s->olen == (dlen ? 4u : 0u));
        assert(s->reserved == retained_cost(4, dlen));
        assert(atomic_load(&g_gout) == s->reserved);
        g_release(s); stop_worker(worker); assert(!atomic_load(&g_gout));
    }
    g_dec = fake_decode;
}
static void test_offer_shutdown(void) {
    uint8_t in[4] = {1, 2, 3, 4}; int64_t c = cost(4, 4); reset(c);
    atomic_store(&block_call, 2); pthread_t t; assert(!pthread_create(&t, NULL, offer_thread, in)); wait_for(&alloc_blocked);
    granny_finish("admission"); assert(atomic_load(&g_gout) == c);
    atomic_store(&unblock_alloc, 1); assert(!pthread_join(t, NULL)); assert(!atomic_load(&g_gout)); assert(!g_qhead);
}
static void test_failures(void) {
    uint8_t in[4] = {1, 2, 3, 4};
    for (int f = 1; f <= 11; f++) {
        reset(cost(4, 4)); g_gself = 1; atomic_store(&fail_call, f);
        g_add(in, 4, 0, 4, 4);
        if (f <= 2) { assert(atomic_load(&g_nfail)); granny_finish("alloc"); }
        else {
            pthread_t t = worker_start(); wait_count(&g_nfail); stop_worker(t);
        }
        assert(!atomic_load(&g_gout));
    }
    reset(cost(4, 4)); atomic_store(&fail_decoder, 1); g_add(in, 4, 0, 4, 4);
    pthread_t t = worker_start(); wait_count(&g_nfail); stop_worker(t); assert(!atomic_load(&g_gout));
    reset(cost(4, 4)); g_add(in, 4, 0, 4, 4); t = worker_start(); wait_count(&g_ndone);
    atomic_store(&fail_owner_key, 1); assert(!g_lookup(4, in, 4));
    assert(atomic_load(&g_nfail) == 1 && !atomic_load(&g_gout)); stop_worker(t);
}
static void *producer(void *p) { uint8_t *in = p; for (int i = 0; i < 1000; i++) g_add(in, 4, 0, 4, 4); return NULL; }
static void *consumer(void *p) { uint8_t *in = p; for (int i = 0; i < 4000; i++) assert(!g_lookup(4, in, 4)); return NULL; }
static void test_contention(void) {
    uint8_t in[4] = {1, 2, 3, 4}; int64_t c = cost(4, 4); reset(c * 8);
    pthread_t threads[8]; for (int i = 0; i < 8; i++) assert(!pthread_create(&threads[i], NULL, producer, in));
    for (int i = 0; i < 8; i++) assert(!pthread_join(threads[i], NULL));
    assert(atomic_load(&g_gpeak) <= g_gcap); assert(atomic_load(&g_gout) == c * 8);
    for (int i = 0; i < 8; i++) assert(!g_lookup(4, in, 4));
    assert(!g_qhead && !atomic_load(&g_gout)); granny_finish("contention");
    reset(c * 8);
    for (int i = 0; i < 4; i++) assert(!pthread_create(&threads[i], NULL, producer, in));
    for (int i = 4; i < 8; i++) assert(!pthread_create(&threads[i], NULL, consumer, in));
    for (int i = 0; i < 8; i++) assert(!pthread_join(threads[i], NULL));
    assert(atomic_load(&g_gpeak) <= g_gcap); granny_finish("offer/claim contention");
    assert(!atomic_load(&g_gout));
}
static void *transition_producer(void *p) {
    uint8_t *in = p;
    for (int i = 0; i < 1000; i++) {
        g_add(in, 4, 0, 4, 4);
        assert(atomic_load(&g_gout) >= 0 && atomic_load(&g_gout) <= g_gcap);
        if (!(i % 16)) usleep(1);
    }
    return NULL;
}
static void *transition_consumer(void *p) {
    uint8_t *in = p;
    for (int i = 0; i < 4000; i++) {
        gseg *s = g_lookup(4, in, 4);
        if (s) g_release(s);
        assert(atomic_load(&g_gout) >= 0 && atomic_load(&g_gout) <= g_gcap);
        if (!(i % 16)) usleep(1);
    }
    return NULL;
}
static void test_transition_contention(int stop_during) {
    uint8_t in[4] = {1, 2, 3, 4}; reset(cost(4, 4) * 8); g_gself = 1;
    pthread_t workers[2] = {worker_start(), worker_start()}, clients[6];
    g_add(in, 4, 0, 4, 4); wait_count(&g_ndone);
    for (int i = 0; i < 4; i++) assert(!pthread_create(&clients[i], NULL, transition_producer, in));
    for (int i = 4; i < 6; i++) assert(!pthread_create(&clients[i], NULL, transition_consumer, in));
    if (stop_during) {
        granny_finish("transition/shutdown contention");
    }
    for (int i = 0; i < 6; i++) assert(!pthread_join(clients[i], NULL));
    if (!stop_during) granny_finish("transition/claim contention");
    for (int i = 0; i < 2; i++) assert(!pthread_join(workers[i], NULL));
    assert(!atomic_load(&g_gout) && atomic_load(&g_gpeak) <= g_gcap);
    assert(!g_qhead);
    for (unsigned i = 0; i < (1u << GH_BITS); i++) assert(!g_gh[i]);
}
// Pause the first synthetic decode chunk until shutdown has returned. This
// exposes work and allocations performed after stop, without any game input.
static _Atomic int probe_calls, probe_entered, probe_release, probe_pause_at;
static _Atomic uint32_t probe_sink;
static uint64_t stop_probe_decode(uint64_t c, uint64_t p, uint64_t n) {
    int call = atomic_fetch_add(&probe_calls, 1) + 1;
    if (call == atomic_load(&probe_pause_at)) {
        atomic_store(&probe_entered, 1);
        while (!atomic_load(&probe_release)) usleep(1000);
    }
    uint32_t v = (uint32_t)n;
    for (unsigned i = 0; i < 400000; i++) v = v * 1664525u + 1013904223u;
    atomic_fetch_xor(&probe_sink, v);
    return fake_decode(c, p, n);
}
static void test_stop_probe(int selftest, int pause_at, int expected_calls, int expected_allocations) {
    enum { N = G_CHUNK * 4 };
    uint8_t input[N]; memset(input, 0x5a, sizeof input);
    pthread_once(&g_once, fake_setup_once);
    reset(cost(N, N)); g_gself = selftest; g_dec = stop_probe_decode;
    atomic_store(&probe_calls, 0); atomic_store(&probe_entered, 0); atomic_store(&probe_release, 0); atomic_store(&probe_pause_at, pause_at);
    g_add(input, N, 0, N, N);
    pthread_t worker = worker_start(); wait_for(&probe_entered);
    assert(atomic_load(&g_gout) == cost(N, N));
    granny_finish("synthetic stop probe");
    assert(atomic_load(&g_gout) == cost(N, N));
    uint64_t start = now_ns(); atomic_store(&probe_release, 1);
    assert(!pthread_join(worker, NULL)); uint64_t elapsed = now_ns() - start;
    int calls = atomic_load(&probe_calls), allocations = atomic_load(&alloc_calls);
    printf("stop_probe selftest=%d pause_at=%d decode_calls=%d allocation_calls=%d post_stop_ms=%.3f reserved_end=%lld failures=%u\n",
           selftest, pause_at, calls, allocations, elapsed / 1e6, (long long)atomic_load(&g_gout), atomic_load(&g_nfail));
    assert(!atomic_load(&g_gout) && !atomic_load(&g_nfail) && !atomic_load(&g_ndone));
    if (expected_calls >= 0) assert(calls == expected_calls && allocations == expected_allocations);
}
static void test_active_probe(int selftest) {
    enum { N = G_CHUNK * 4, CANDIDATES = 64 };
    uint8_t input[N]; memset(input, 0x5a, sizeof input);
    pthread_once(&g_once, fake_setup_once);
    reset(cost(N, N) * CANDIDATES); g_gself = selftest; g_dec = stop_probe_decode;
    atomic_store(&probe_calls, 0); atomic_store(&probe_pause_at, 0);
    for (int i = 0; i < CANDIDATES; i++) g_add(input, N, 0, N, N);
    assert(atomic_load(&g_nseg) == CANDIDATES);
    uint64_t start = now_ns(); pthread_t worker = worker_start();
    for (int i = 0; i < 20000 && atomic_load(&g_ndone) < CANDIDATES; i++) usleep(1000);
    assert(atomic_load(&g_ndone) == CANDIDATES); uint64_t elapsed = now_ns() - start;
    int calls = atomic_load(&probe_calls), allocations = atomic_load(&alloc_calls);
    assert(calls == CANDIDATES * (selftest ? 16 : 8) && !atomic_load(&g_nfail));
    granny_finish("synthetic active probe"); assert(!pthread_join(worker, NULL)); assert(!atomic_load(&g_gout));
    printf("active_probe selftest=%d candidates=%d decode_calls=%d allocation_calls=%d elapsed_ms=%.3f reserved_end=%lld\n",
           selftest, CANDIDATES, calls, allocations, elapsed / 1e6, (long long)atomic_load(&g_gout));
}
static void *init_thread(void *arg) { (void)arg; uint8_t dummy = 0; granny_offer(&dummy, 0); return NULL; }
static void *finish_thread(void *arg) { (void)arg; granny_finish("initialization race"); return NULL; }
static void test_real_initialization(int race_stop, int early_stop) {
    setenv("DM_GRANNY_THREADS", "0", 1);
    pthread_once(&g_fns_once, fake_functions_once);
    if (early_stop) granny_finish("before initialization");
    pthread_t ts[32], stop;
    for (int i = 0; i < 32; i++) assert(!pthread_create(&ts[i], NULL, init_thread, NULL));
    if (race_stop) assert(!pthread_create(&stop, NULL, finish_thread, NULL));
    for (int i = 0; i < 32; i++) assert(!pthread_join(ts[i], NULL));
    if (race_stop) assert(!pthread_join(stop, NULL)); else granny_finish("init");
    int expected = getenv("DM_GRANNY_VERIFY") ? 2 : (getenv("DM_GRANNY_PRE") && !strcmp(getenv("DM_GRANNY_PRE"), "0")) ? 0 : 1;
    assert(g_gmode == expected && atomic_load(&g_gstop)); assert(!atomic_load(&g_gout));
}
int main(int argc, char **argv) {
    alarm(30);
    if (argc == 5 && !strcmp(argv[1], "stop-probe")) {
        test_stop_probe(atoi(argv[2]), 1, atoi(argv[3]), atoi(argv[4])); return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "active-probe")) { test_active_probe(atoi(argv[2])); return 0; }
    if (argc > 1) { test_real_initialization(!strcmp(argv[1], "init-stop"), !strcmp(argv[1], "early-stop")); puts("Granny initialization passed"); return 0; }
    pthread_once(&g_once, fake_setup_once);
    for (int selftest = 0; selftest <= 1; selftest++)
        for (int f = 1; f <= (selftest ? 6 : 2); f++)
            for (int stop = 0; stop <= 1; stop++) test_retained_transition(selftest, f, stop);
    test_retained_owner_free(); test_retained_capacity();
    test_pending(); test_busy_foreground(); test_two_busy_workers(); test_offer_parser(); run_chunks(1, 0); run_chunks(1, 1);
    run_chunks(2, 0); run_chunks(2, 1); test_claim_shutdown(0); test_claim_shutdown(1);
    test_claim_release_after_shutdown(); test_deferred_cancellation(); test_offer_shutdown();
    test_failures(); test_contention(); test_transition_contention(0); test_transition_contention(1);
    for (int selftest = 0; selftest <= 1; selftest++)
        for (int pass = 0; pass < (selftest ? 4 : 2); pass++) {
            test_stop_probe(selftest, pass * 4 + 1, pass * 4 + 1, 4 + pass * 2);
            test_stop_probe(selftest, pass * 4 + 4, pass * 4 + 4, 4 + pass * 2);
        }
    puts("Granny budget tests passed");
    return 0;
}
