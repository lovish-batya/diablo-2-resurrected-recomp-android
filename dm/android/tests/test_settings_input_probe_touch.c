/* Run the existing real touch bridge regression with observation enabled. */
#define main dm_existing_touch_test_main
#include "test_touch_snapshot.c"
#undef main
#include "../settings_input_probe.h"
#include <assert.h>
int main(void) {
    dm_settings_probe_enable(1);
    int result = dm_existing_touch_test_main();
    dm_settings_probe_report report;
    assert(!result && dm_settings_probe_finish(&report));
    assert(report.count[DM_SP_TOUCH_ENQUEUE] && report.count[DM_SP_TOUCH_DOWN] &&
           report.count[DM_SP_TOUCH_UP] && report.count[DM_SP_SAMPLE]);
    fixture(0);
    dm_settings_probe_enable(1);
    for (unsigned i = 0; i < 257; ++i) dm_android_touch_event(1, 0, 100, 100);
    assert(head == tail);
    assert(dm_settings_probe_finish(&report));
    assert(report.count[DM_SP_TOUCH_ENQUEUE] == 256 && report.queue_dropped == 257 && report.incomplete);
    fixture(0);
    dm_settings_probe_enable(1);
    for (unsigned i = 0; i < 4; ++i) dm_android_touch_event(1, 0, 100, 100);
    dm_android_touch_focus(0);
    assert(dm_settings_probe_finish(&report) && report.queue_dropped == 4 && report.incomplete);
    puts("PASS real touch bridge with aggregate probe enabled");
    return result;
}
