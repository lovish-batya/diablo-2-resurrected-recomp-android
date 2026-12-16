#pragma once
/* Only the opt-in Debug JNI target includes the control implementation. */
#if defined(DM_ANDROID_DEBUG_ENV) && defined(DM_TESTPROBE_LAUNCH)
#include <errno.h>
#include <string.h>
#include <sys/stat.h>

enum probe_phase { PROBE_FRESH, PROBE_ARMED, PROBE_RUNNING, PROBE_FAILED };
struct probe_state { enum probe_phase phase; int hundredths; };
typedef int (*probe_setenv)(const char *, const char *, int, void *);
typedef const char *(*probe_getenv)(const char *, void *);

static int probe_debug_file_absent(const char *path) {
    struct stat s;
    if (!path || !*path) return 0;
    if (lstat(path, &s) == 0) return 0;
    return errno == ENOENT;
}
static int probe_arm(struct probe_state *s, const char *process, int hundredths,
                     int debug_file_is_absent, int native_started) {
    if (!s || s->phase != PROBE_FRESH || !process ||
        strcmp(process, "com.lovish.d2rmobile.testprobe") ||
        (hundredths != 60 && hundredths != 75) ||
        debug_file_is_absent != 1 || native_started != 0) {
        if (s) s->phase = PROBE_FAILED;
        return -1;
    }
    s->hundredths = hundredths; s->phase = PROBE_ARMED;
    return 0;
}
static int probe_verify(struct probe_state *s, probe_getenv get, void *ctx) {
    if (!s || !get || s->phase == PROBE_FRESH || s->phase == PROBE_FAILED) return -1;
    const char *scale = get("DM_3D_SCALE", ctx);
    const char *dyn = get("DM_3D_SCALE_DYN", ctx);
    const char *gpu = get("DM_3D_SCALE_GPU", ctx);
    if (!scale || !dyn || !gpu ||
        strcmp(scale, s->hundredths == 60 ? "0.60" : "0.75") ||
        strcmp(dyn, "0") || strcmp(gpu, "0")) {
        s->phase = PROBE_FAILED; return -1;
    }
    return 0;
}
static int probe_apply(struct probe_state *s, probe_setenv put, probe_getenv get, void *ctx) {
    if (!s || s->phase != PROBE_ARMED || !put || !get) {
        if (s) s->phase = PROBE_FAILED;
        return -1;
    }
    const char *value = s->hundredths == 60 ? "0.60" : "0.75";
    if (put("DM_3D_SCALE", value, 1, ctx) ||
        put("DM_3D_SCALE_DYN", "0", 1, ctx) ||
        put("DM_3D_SCALE_GPU", "0", 1, ctx) ||
        probe_verify(s, get, ctx)) {
        s->phase = PROBE_FAILED; return -1;
    }
    s->phase = PROBE_RUNNING;
    return 0;
}
#endif
