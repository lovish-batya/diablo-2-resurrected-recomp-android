#pragma once

// Bounded, value-only diagnostics for the existing Chronicle sort dropdown.
// No widget addresses, text, coordinates, or game data are retained.
typedef struct {
    int initialized, present, open, selection;
    unsigned emitted;
} dm_dropdown_observer;

static inline int dm_dropdown_observer_sample(dm_dropdown_observer *s,
                                              int present, int open, int selection) {
    if (!s || (present != 0 && present != 1) || (open != 0 && open != 1) ||
        selection < -1 || selection > 2 || (!present && selection != -1))
        return 0;
    int changed = !s->initialized || s->present != present ||
                  s->open != open || s->selection != selection;
    s->initialized = 1;
    s->present = present;
    s->open = open;
    s->selection = selection;
    if (!changed || s->emitted >= 96) return 0;
    ++s->emitted;
    return 1;
}
