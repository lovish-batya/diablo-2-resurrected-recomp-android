#ifndef DM_FSR_SETTINGS_MODEL_H
#define DM_FSR_SETTINGS_MODEL_H

#include <stdint.h>

// Persisted prototype compatibility: 0 = original, 1..4 = FSR levels 0..3.
static inline int dm_fsr_mode_encode(int enabled, int level) {
    if ((enabled != 0 && enabled != 1) || level < 0 || level > 3) return -1;
    return enabled ? level + 1 : 0;
}
static inline int dm_fsr_mode_decode(int mode, int *enabled, int *level) {
    if (mode < 0 || mode > 4 || !enabled || !level) return 0;
    *enabled = mode != 0;
    *level = mode ? mode - 1 : 0;
    return 1;
}
// Four explicitly stepped stops, nearest stop wins. Caller must first verify
// the touch started on the visible track and obey clipping and modal rules.
static inline int dm_fsr_level_at_position(int x, int left, int right) {
    int64_t width = (int64_t)right - left;
    if (width <= 0) return -1;
    int64_t pos = (int64_t)x - left;
    if (pos < 0) pos = 0;
    if (pos > width) pos = width;
    return (int)((3 * pos + width / 2) / width);
}
static inline int dm_fsr_level_step(int level, int direction) {
    if (level < 0 || level > 3 || (direction != -1 && direction != 1)) return -1;
    int next = level + direction;
    return next < 0 ? 0 : next > 3 ? 3 : next;
}

// The newer five-choice control must not quantize legacy 20% on load. The
// domain records which renderer API owns the index until the user explicitly
// chooses a five-choice value. This model does not itself persist or render.
enum { DM_FSR_SHARP_LEGACY = 0, DM_FSR_SHARP_FIVE = 1 };
typedef struct {
    int enabled, domain, level;
} dm_fsr_choice;

static inline int dm_fsr_choice_valid(dm_fsr_choice c) {
    return (c.enabled == 0 || c.enabled == 1) &&
           ((c.domain == DM_FSR_SHARP_LEGACY && c.level >= 0 && c.level <= 3) ||
            (c.domain == DM_FSR_SHARP_FIVE && c.level >= 0 && c.level <= 4));
}

// -1 denotes an absent optional key; any other invalid value fails closed.
// mode -1 means no saved upscaler choice, whose testprobe default is FSR/50%.
static inline int dm_fsr_choice_from_storage(int mode, int legacy_sharp,
                                             int five_sharp, dm_fsr_choice *out) {
    if (!out) return 0;
    *out = (dm_fsr_choice){0, DM_FSR_SHARP_LEGACY, 0};
    if (mode < -1 || mode > 4 || legacy_sharp < -1 || legacy_sharp > 3 ||
        five_sharp < -1 || five_sharp > 4) return 0;
    int enabled = mode == -1 || mode != 0;
    if (five_sharp >= 0)
        *out = (dm_fsr_choice){enabled, DM_FSR_SHARP_FIVE, five_sharp};
    else if (mode > 0)
        *out = (dm_fsr_choice){1, DM_FSR_SHARP_LEGACY, mode - 1};
    else if (legacy_sharp >= 0)
        *out = (dm_fsr_choice){enabled, DM_FSR_SHARP_LEGACY, legacy_sharp};
    else
        *out = (dm_fsr_choice){enabled, DM_FSR_SHARP_FIVE, 2};
    return 1;
}

typedef struct {
    dm_fsr_choice applied, pending;
} dm_fsr_choice_transaction;

static inline int dm_fsr_choice_equal(dm_fsr_choice a, dm_fsr_choice b) {
    return a.enabled == b.enabled && a.domain == b.domain && a.level == b.level;
}
static inline int dm_fsr_choice_set_enabled(dm_fsr_choice_transaction *t, int enabled) {
    if (!t || !dm_fsr_choice_valid(t->pending) || (enabled != 0 && enabled != 1)) return 0;
    t->pending.enabled = enabled;
    return 1;
}
static inline int dm_fsr_choice_set_five(dm_fsr_choice_transaction *t, int level) {
    if (!t || !dm_fsr_choice_valid(t->pending) || !t->pending.enabled ||
        level < 0 || level > 4) return 0;
    t->pending.domain = DM_FSR_SHARP_FIVE;
    t->pending.level = level;
    return 1;
}
static inline void dm_fsr_choice_cancel(dm_fsr_choice_transaction *t) {
    if (t) t->pending = t->applied;
}
static inline void dm_fsr_choice_default(dm_fsr_choice_transaction *t) {
    if (t) t->pending = (dm_fsr_choice){1, DM_FSR_SHARP_FIVE, 2};
}
static inline int dm_fsr_choice_apply(dm_fsr_choice_transaction *t) {
    if (!t || !dm_fsr_choice_valid(t->pending)) return 0;
    t->applied = t->pending;
    return 1;
}

#endif
