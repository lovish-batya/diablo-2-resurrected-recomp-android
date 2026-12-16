// Optional host pump diagnostics; see dm_prof.h.
#include "dm_prof.h"
#include "hle.h"
#include <errno.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
extern int thread_selfcounts(int type, void *buf, size_t nbytes);
enum { IPF_UNSET, IPF_OFF, IPF_INSTR, IPF_TIME };
static atomic_int g_mode;
static int ipf_mode(void) {
    int mode = atomic_load_explicit(&g_mode, memory_order_relaxed);
    if (mode == IPF_UNSET) {
        const char *e = getenv("DM_PUMP_PROF"), *time = getenv("DM_PUMP_TIME_PROF");
        int instr = e && strcmp(e, "0");
        int timed = time && !strcmp(time, "1");
        int selected = timed ? IPF_TIME : instr ? IPF_INSTR : IPF_OFF;
        int expected = IPF_UNSET;
        if (atomic_compare_exchange_strong_explicit(&g_mode, &expected, selected,
                                                   memory_order_relaxed, memory_order_relaxed)) {
            if (timed && instr) LOG("DM_PUMP_TIME_PROF=1 and DM_PUMP_PROF both set; using per-thread CPU time, not instruction counts");
            mode = selected;
        } else mode = expected;
    }
    return mode;
}
int dm_ipf_on(void) { return ipf_mode() != IPF_OFF; }
enum { NMOD = 48 };
static struct {
    const char *name[NMOD];
    uint64_t sum[NMOD], n_frames, last, samples;
    int n, have_last, invalid;
} g_t[2];

uint64_t dm_ipf_sample(int t) {
    if (ipf_mode() != IPF_TIME) {
        uint64_t c[2] = { 0, 0 };
        thread_selfcounts(1, c, sizeof c);
        return c[0];  // Preserve the existing Apple instruction mode.
    }
    struct timespec ts;
    int saved_errno = errno;
#ifdef CLOCK_THREAD_CPUTIME_ID
    int rc = clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
#else
    int rc = -1;
#endif
    errno = saved_errno;
    if (rc || ts.tv_sec < 0 || ts.tv_nsec < 0 || ts.tv_nsec >= 1000000000L ||
        (uint64_t)ts.tv_sec > (UINT64_MAX - 1 - (uint64_t)ts.tv_nsec) / 1000000000ULL) {
        g_t[t].invalid = 1;
        return UINT64_MAX;
    }
    uint64_t value = (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
    if (g_t[t].have_last && value < g_t[t].last) {
        g_t[t].invalid = 1;
        return UINT64_MAX;
    }
    g_t[t].last = value;
    g_t[t].have_last = 1;
    return value;
}

static void ipf_add(int t, const char *name, uint64_t value) {
    int i = 0; for (; i < g_t[t].n && g_t[t].name[i] != name; i++) {}
    if (i == g_t[t].n) {
        if (i >= NMOD) { if (ipf_mode() == IPF_TIME) g_t[t].invalid = 1; return; }
        g_t[t].name[i] = name; g_t[t].n++;
    }
    if (ipf_mode() == IPF_TIME && UINT64_MAX - g_t[t].sum[i] < value) {
        g_t[t].invalid = 1;
        return;
    }
    g_t[t].sum[i] += value;
}
void dm_ipf_finish(int t, const char *name, uint64_t start) {
    uint64_t end = dm_ipf_sample(t);
    if (ipf_mode() == IPF_TIME) {
        if (start == UINT64_MAX || end == UINT64_MAX || end < start) {
            g_t[t].invalid = 1;
            return;
        }
        g_t[t].samples++;
    }
    ipf_add(t, name, end - start);
}
void dm_ipf_frame(int t) {
    if (!dm_ipf_on() || ++g_t[t].n_frames % 600) return;
    int timed = ipf_mode() == IPF_TIME;
    int ord[NMOD], n = g_t[t].n; uint64_t tot = 0;
    for (int i = 0; i < n; i++) {
        ord[i] = i;
        if (timed && UINT64_MAX - tot < g_t[t].sum[i]) g_t[t].invalid = 1;
        else tot += g_t[t].sum[i];
    }
    if (timed && (g_t[t].invalid || !g_t[t].samples)) {
        LOG("[pump per-thread CPU time] %s: last 600 %s unavailable (clock error, non-monotonic counter, overflow, capacity, or no samples); window discarded",
            t ? "server" : "main", t ? "ticks" : "controller reads");
        goto reset;
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (g_t[t].sum[ord[j]] > g_t[t].sum[ord[i]]) { int x = ord[i]; ord[i] = ord[j]; ord[j] = x; }
    char ln[1600]; int o = 0; ln[0] = 0;
    for (int k = 0; k < n && o < (int)sizeof ln - 80; k++) {
        int i = ord[k];
        o += snprintf(ln + o, sizeof ln - o, timed ? " %s %.3f" : " %s %.1fk",
                      g_t[t].name[i], g_t[t].sum[i] / 600.0 / 1000.0);
    }
    if (timed)
        LOG("[pump per-thread CPU time] %s last 600 %s: inclusive pump sum %.3f us/%s; pumps (us/%s):%s (nested pumps overlap)",
            t ? "server" : "main", t ? "ticks" : "controller reads", tot / 600.0 / 1000.0,
            t ? "tick" : "read", t ? "tick" : "read", ln);
    else
        LOG("[每帧指令] %s 近 600 %s 合计 %.1fk 条/%s：%s", t ? "服务端拍" : "主线程取手柄处", t ? "拍" : "帧", tot / 600.0 / 1000.0, t ? "拍" : "帧", ln);
reset:
    memset(g_t[t].sum, 0, sizeof g_t[t].sum);
    g_t[t].invalid = 0;
    g_t[t].samples = 0;
    g_t[t].have_last = 0;
    g_t[t].last = 0;
}
#include "dm_widget.h"
int dm_ui_top_chk_on(void) { static int on = -1; if (on < 0) { const char *e = getenv("DM_TEST_FINDCHK"); on = e && strcmp(e, "0"); } return on; }
static uint64_t full_find(uint64_t w, const char *name, int dep) {
    if (!w || dep > 14) return 0; const char *nm = *(const char **)(uintptr_t)(w + 8); if (nm && !strcmp(nm, name)) return w;
    uint64_t ch = *(uint64_t *)(uintptr_t)(w + 0x58), n = *(uint64_t *)(uintptr_t)(w + 0x60); if (!ch || n > 256) return 0;
    for (uint64_t i = 0; i < n; i++) { uint64_t r = full_find(*(uint64_t *)(uintptr_t)(ch + 8 * i), name, dep + 1); if (r) return r; }
    return 0;
}
void dm_ui_top_chk(uint64_t root, const char *name, uint64_t got) {
    static uint64_t n_ok; uint64_t want = full_find(root, name, 1);
    if (want != got) { static int k; if (k++ < 20) LOG("【红】顶层面板对拍：「%s」只扫根下一层得 %#llx，全树深搜得 %#llx", name, (unsigned long long)got, (unsigned long long)want); }
    else if (++n_ok % 20000 == 0) LOG("顶层面板对拍：已核 %llu 次一致", (unsigned long long)n_ok);
}
