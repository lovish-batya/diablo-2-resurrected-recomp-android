#include "settings_input_probe.h"
#include <stdatomic.h>
#include <string.h>

#if !defined(DM_SETTINGS_INPUT_PROBE) || defined(NDEBUG)
#error "Settings input probe is Debug-only"
#endif
#if defined(DM_SETTINGS_PROBE_TEST) && defined(__ANDROID__)
#error "Test hooks must not be built for Android"
#endif

static atomic_flag guard = ATOMIC_FLAG_INIT;
static _Atomic unsigned enabled;
/* JNI lifecycle calls come from the Activity's UI thread. */
static _Atomic unsigned lifecycle;
/* UINT32_MAX means the reporting cutoff has closed contention accounting. */
static _Atomic uint32_t contention;
static dm_settings_probe_report state;
static unsigned observed, armed, started;

static uint32_t plus(uint32_t a, uint32_t b) {
    return UINT32_MAX - a < b ? UINT32_MAX : a + b;
}
static void lost_contention(void) {
    uint32_t n = atomic_load(&contention);
    while (n < UINT32_MAX - 1 &&
           !atomic_compare_exchange_weak(&contention, &n, n + 1)) {}
}
void dm_settings_probe_enable(int on) {
    /* Called once on startup, before the host and input threads start. */
    if (!on) return;
    memset(&state, 0, sizeof state);
    observed = armed = started = 0;
    atomic_store(&contention, 0);
    atomic_store(&enabled, 1);
}
void dm_settings_probe_event(enum dm_settings_probe_event event, unsigned count) {
    if (!atomic_load(&enabled) || event < 0 || event >= DM_SP_EVENT_COUNT) return;
    if (atomic_flag_test_and_set(&guard)) { lost_contention(); return; }
    if (!atomic_load(&enabled)) { atomic_flag_clear(&guard); return; }
    /* Avoid filling the bounded window on unrelated idle mouse dispatches. */
    if (!started) {
        if (event != DM_SP_TOUCH_ENQUEUE && event != DM_SP_PAD_UPDATE) {
            atomic_flag_clear(&guard); return;
        }
        started = 1;
    }
    if (observed >= DM_SP_LIMIT) {
        state.budget_dropped = plus(state.budget_dropped, 1);
        atomic_flag_clear(&guard); return;
    }
    ++observed;
    ++state.count[event];
    if (event == DM_SP_TOUCH_DROP) state.queue_dropped = plus(state.queue_dropped, count);
    if ((event == DM_SP_TOUCH_DOWN || event == DM_SP_PAD_UPDATE) && !state.shadow_attempt) armed = 1;
    if (event == DM_SP_DISPATCH_BEGIN) ++state.dispatch_open;
    if (event == DM_SP_DISPATCH_END) {
        if (state.dispatch_open) --state.dispatch_open;
        else ++state.dispatch_unmatched;
    }
    /* A synthetic boundary, not a category switch or an input-safe point. */
    if ((event == DM_SP_TOUCH_BATCH || event == DM_SP_SAMPLE) && armed && !state.shadow_attempt) {
        state.shadow_attempt = 1;
        state.dispatch_before_shadow = state.count[DM_SP_DISPATCH_BEGIN];
        state.dispatch_overlap = state.dispatch_open != 0;
    }
    atomic_flag_clear(&guard);
}
int dm_settings_probe_finish(dm_settings_probe_report *out) {
    if (!out || !atomic_exchange(&enabled, 0)) return 0;
    memset(out, 0, sizeof *out);
    if (atomic_flag_test_and_set(&guard)) {
        (void)atomic_exchange(&contention, UINT32_MAX);
        out->incomplete = out->snapshot_busy = 1;
        return 1;
    }
    uint32_t missed = atomic_exchange(&contention, UINT32_MAX);
    *out = state;
    out->contention_dropped = missed;
    out->incomplete = !!(out->budget_dropped || missed || out->dispatch_unmatched ||
                         out->dispatch_open || out->queue_dropped);
    atomic_flag_clear(&guard);
    return 1;
}
void dm_settings_probe_configure(int on) { atomic_store(&lifecycle, on ? 1u : 0u); }
int dm_settings_probe_configured(void) { return atomic_load(&lifecycle) != 0; }
int dm_settings_probe_focus(int event, dm_settings_probe_report *out) {
    unsigned expected;
    if (event == 0) {
        expected = 1;
        if (atomic_compare_exchange_strong(&lifecycle, &expected, 2)) return 0;
        expected = 3;
        if (atomic_compare_exchange_strong(&lifecycle, &expected, 4))
            return dm_settings_probe_finish(out);
    } else if (event == 2 || event == 3) {
        expected = 2;
        if (atomic_compare_exchange_strong(&lifecycle, &expected, 3))
            dm_settings_probe_enable(1);
    }
    return 0;
}
#if defined(DM_SETTINGS_PROBE_TEST)
void dm_settings_probe_test_lock(int locked) {
    if (locked) (void)atomic_flag_test_and_set(&guard);
    else atomic_flag_clear(&guard);
}
#endif
