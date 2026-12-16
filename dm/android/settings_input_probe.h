#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline int dm_settings_probe_process_matches(const char *name, size_t length) {
    static const char expected[] = "com.lovish.d2rmobile.testprobe";
    return name && length == sizeof expected && !memcmp(name, expected, sizeof expected);
}

/* Event classes only: never pass coordinates, identities, buttons or text. */
enum dm_settings_probe_event {
    DM_SP_TOUCH_ENQUEUE, DM_SP_TOUCH_DOWN, DM_SP_TOUCH_MOVE, DM_SP_TOUCH_UP,
    DM_SP_TOUCH_CANCEL, DM_SP_TOUCH_DROP, DM_SP_TOUCH_BATCH,
    DM_SP_RAW_TOUCH, DM_SP_PAD_UPDATE, DM_SP_SAMPLE, DM_SP_DISPATCH_BEGIN, DM_SP_DISPATCH_END,
    DM_SP_EVENT_COUNT
};
enum { DM_SP_LIMIT = 2048 };
typedef struct {
    uint32_t count[DM_SP_EVENT_COUNT];
    uint32_t queue_dropped, budget_dropped, contention_dropped;
    uint32_t shadow_attempt, dispatch_before_shadow, dispatch_overlap;
    uint32_t dispatch_open, dispatch_unmatched, incomplete, snapshot_busy;
} dm_settings_probe_report;

void dm_settings_probe_enable(int enabled);
void dm_settings_probe_event(enum dm_settings_probe_event event, unsigned count);
int dm_settings_probe_finish(dm_settings_probe_report *out);
void dm_settings_probe_configure(int enabled);
/* True only after the debug-env and exact-process checks authorize the probe. */
int dm_settings_probe_configured(void);
int dm_settings_probe_focus(int event, dm_settings_probe_report *out);

#if defined(DM_SETTINGS_PROBE_TEST) && !defined(__ANDROID__)
void dm_settings_probe_test_lock(int locked);
#endif
