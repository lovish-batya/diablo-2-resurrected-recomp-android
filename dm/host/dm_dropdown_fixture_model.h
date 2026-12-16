// Isolated in-memory diagnostic state. This model never accesses game settings.
#pragma once

typedef struct {
    int applied;
    int pending;
    int displayed;
    int sync_display;
} dm_dropdown_fixture;

enum {
    DM_DDF_SET_B = 1,
    DM_DDF_APPLY,
    DM_DDF_DISCARD,
    DM_DDF_DEFAULT
};

// Focus 0 is the native dropdown; 1..4 are the mock controls. -1 means the
// following real FPS row. No movement wraps into another settings category.
static inline int dm_ddf_focus_step(int focus, int direction) {
    if (focus < -1 || focus > 4 || (direction != -1 && direction != 0 && direction != 1))
        return -1;
    if (!direction) return focus;
    if (focus == -1) return direction < 0 ? 4 : -1;
    if (direction > 0) return focus < 4 ? focus + 1 : -1;
    return focus > 0 ? focus - 1 : 0;
}

static inline int dm_ddf_block_real_transaction(int armed, int authorized, int custom_open, int popup_open) {
    // Once armed, keep blocking through popup dismissal and page closure.
    return armed || (authorized && custom_open && popup_open);
}

static inline void dm_ddf_init(dm_dropdown_fixture *s) {
    *s = (dm_dropdown_fixture){0, 0, -1, 1};
}

static inline int dm_ddf_command(dm_dropdown_fixture *s, int command) {
    switch (command) {
    case DM_DDF_SET_B: s->pending = 1; s->sync_display = 1; return 1;
    case DM_DDF_APPLY: s->applied = s->pending; return 1;
    case DM_DDF_DISCARD: s->pending = s->applied; s->sync_display = 1; return 1;
    case DM_DDF_DEFAULT: s->pending = 0; s->sync_display = 1; return 1;
    default: return 0;
    }
}

// Call only for a recognized displayed value after the initial synchronization.
// A same-value selection is inherently unobservable by text comparison.
static inline int dm_ddf_observe(dm_dropdown_fixture *s, int displayed) {
    if (displayed < 0 || displayed >= 5 || s->sync_display) return 0;
    if (s->displayed == displayed) return 0;
    s->displayed = displayed;
    s->pending = displayed;
    return 1;
}

static inline int dm_ddf_synced(dm_dropdown_fixture *s, int displayed) {
    if (!s->sync_display || displayed != s->pending) return 0;
    s->displayed = displayed;
    s->sync_display = 0;
    return 1;
}
