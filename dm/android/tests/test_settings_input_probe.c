#include "../settings_input_probe.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

static void emit(enum dm_settings_probe_event e) { dm_settings_probe_event(e, 1); }
static void *pad_updates(void *p) {
    (void)p;
    for (unsigned i = 0; i < 100; ++i) emit(DM_SP_PAD_UPDATE);
    return NULL;
}
int main(void) {
    dm_settings_probe_report r;
    const char process[] = "com.lovish.d2rmobile.testprobe";
    const char other[sizeof process] = "com.lovish.d2rmobile";
    assert(dm_settings_probe_process_matches(process, sizeof process));
    assert(!dm_settings_probe_process_matches(process, strlen(process)));
    assert(!dm_settings_probe_process_matches(other, sizeof other));
    assert(!dm_settings_probe_process_matches(NULL, sizeof process));
    dm_settings_probe_configure(0);
    assert(!dm_settings_probe_configured());
    assert(!dm_settings_probe_focus(0, &r) && !dm_settings_probe_focus(3, &r));
    dm_settings_probe_configure(1);
    assert(dm_settings_probe_configured());
    assert(!dm_settings_probe_focus(3, &r));
    emit(DM_SP_PAD_UPDATE); /* Before first pause, nothing is collected. */
    assert(!dm_settings_probe_focus(0, &r));
    assert(!dm_settings_probe_focus(3, &r));
    emit(DM_SP_PAD_UPDATE); emit(DM_SP_SAMPLE);
    assert(dm_settings_probe_focus(0, &r) && r.shadow_attempt &&
           r.count[DM_SP_PAD_UPDATE] == 1);
    assert(!dm_settings_probe_focus(3, &r) && !dm_settings_probe_focus(0, &r));
    assert(dm_settings_probe_configured());
    dm_settings_probe_configure(0);
    assert(!dm_settings_probe_configured());
    emit(DM_SP_TOUCH_ENQUEUE);
    assert(!dm_settings_probe_finish(&r));

    dm_settings_probe_enable(1);
    emit(DM_SP_DISPATCH_BEGIN); /* pretrigger intentionally not observed */
    emit(DM_SP_TOUCH_ENQUEUE);
    emit(DM_SP_DISPATCH_BEGIN);
    emit(DM_SP_TOUCH_DOWN);
    emit(DM_SP_TOUCH_BATCH);
    emit(DM_SP_DISPATCH_END);
    emit(DM_SP_TOUCH_UP);
    dm_settings_probe_event(DM_SP_TOUCH_DROP, 3);
    emit(DM_SP_PAD_UPDATE);
    emit(DM_SP_SAMPLE);
    assert(dm_settings_probe_finish(&r));
    assert(r.count[DM_SP_TOUCH_ENQUEUE] == 1 && r.count[DM_SP_TOUCH_UP] == 1);
    assert(r.count[DM_SP_DISPATCH_BEGIN] == 1 && r.count[DM_SP_DISPATCH_END] == 1);
    assert(r.shadow_attempt == 1 && r.dispatch_before_shadow == 1 && r.dispatch_overlap == 1);
    assert(r.queue_dropped == 3 && r.incomplete && !r.dispatch_open);
    emit(DM_SP_TOUCH_ENQUEUE);
    assert(!dm_settings_probe_finish(&r));

    dm_settings_probe_enable(1);
    emit(DM_SP_PAD_UPDATE);
    emit(DM_SP_SAMPLE);
    assert(dm_settings_probe_finish(&r) && r.shadow_attempt && !r.incomplete);

    dm_settings_probe_enable(1);
    emit(DM_SP_PAD_UPDATE);
    emit(DM_SP_DISPATCH_END);
    assert(dm_settings_probe_finish(&r) && r.dispatch_unmatched == 1 && r.incomplete);

    dm_settings_probe_enable(1);
    emit(DM_SP_TOUCH_ENQUEUE);
    for (unsigned i = 0; i < DM_SP_LIMIT; ++i) emit(DM_SP_TOUCH_MOVE);
    assert(dm_settings_probe_finish(&r));
    assert(r.count[DM_SP_TOUCH_MOVE] == DM_SP_LIMIT - 1 && r.budget_dropped == 1 && r.incomplete);

    dm_settings_probe_enable(1);
    dm_settings_probe_test_lock(1);
    emit(DM_SP_PAD_UPDATE);
    dm_settings_probe_test_lock(0);
    assert(dm_settings_probe_finish(&r) && r.contention_dropped == 1 && r.incomplete);

    dm_settings_probe_enable(1);
    dm_settings_probe_test_lock(1);
    assert(dm_settings_probe_finish(&r) && r.incomplete && r.snapshot_busy);
    dm_settings_probe_test_lock(0);

    dm_settings_probe_enable(1);
    emit(DM_SP_PAD_UPDATE);
    pthread_t threads[4];
    for (unsigned i = 0; i < 4; ++i) assert(!pthread_create(&threads[i], NULL, pad_updates, NULL));
    for (unsigned i = 0; i < 4; ++i) assert(!pthread_join(threads[i], NULL));
    assert(dm_settings_probe_finish(&r));
    assert(r.count[DM_SP_PAD_UPDATE] + r.contention_dropped == 401);
    assert(!!r.contention_dropped == !!r.incomplete);
    puts("PASS bounded aggregate, shadow ordering, contention, capacity and cutoff");
    return 0;
}
