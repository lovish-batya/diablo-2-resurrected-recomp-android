#include "../dm_fsr_settings_model.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(void) {
    for (int mode = 0; mode <= 4; ++mode) {
        int enabled = -1, level = -1;
        assert(dm_fsr_mode_decode(mode, &enabled, &level));
        assert(dm_fsr_mode_encode(enabled, level) == mode);
    }
    int enabled, level;
    assert(!dm_fsr_mode_decode(-1, &enabled, &level));
    assert(!dm_fsr_mode_decode(5, &enabled, &level));
    assert(!dm_fsr_mode_decode(1, NULL, &level));
    assert(dm_fsr_mode_encode(2, 0) == -1);
    assert(dm_fsr_mode_encode(1, 4) == -1);
    assert(dm_fsr_level_at_position(-1, 0, 300) == 0);
    assert(dm_fsr_level_at_position(49, 0, 300) == 0);
    assert(dm_fsr_level_at_position(50, 0, 300) == 1);
    assert(dm_fsr_level_at_position(150, 0, 300) == 2);
    assert(dm_fsr_level_at_position(250, 0, 300) == 3);
    assert(dm_fsr_level_at_position(301, 0, 300) == 3);
    assert(dm_fsr_level_at_position(0, 1, 1) == -1);
    assert(dm_fsr_level_at_position(INT_MAX, INT_MIN, INT_MAX) == 3);
    assert(dm_fsr_level_step(0, -1) == 0);
    assert(dm_fsr_level_step(3, 1) == 3);
    assert(dm_fsr_level_step(1, 1) == 2);
    assert(dm_fsr_level_step(2, -1) == 1);
    assert(dm_fsr_level_step(4, -1) == -1);
    assert(dm_fsr_level_step(1, 0) == -1);
    dm_fsr_choice c;
    assert(dm_fsr_choice_from_storage(-1, -1, -1, &c));
    assert(c.enabled == 1 && c.domain == DM_FSR_SHARP_FIVE && c.level == 2);
    assert(dm_fsr_choice_from_storage(0, -1, -1, &c));
    assert(c.enabled == 0 && c.domain == DM_FSR_SHARP_FIVE && c.level == 2);
    for (int legacy = 0; legacy < 4; ++legacy) {
        assert(dm_fsr_choice_from_storage(legacy + 1, -1, -1, &c));
        assert(c.enabled == 1 && c.domain == DM_FSR_SHARP_LEGACY && c.level == legacy);
        dm_fsr_choice_transaction t = {c, c};
        assert(dm_fsr_choice_set_enabled(&t, 0) && t.pending.level == legacy);
        assert(!dm_fsr_choice_set_five(&t, 4));
        assert(dm_fsr_choice_set_enabled(&t, 1));
        assert(dm_fsr_choice_equal(t.pending, c));
        assert(dm_fsr_choice_set_five(&t, 1));
        assert(t.pending.domain == DM_FSR_SHARP_FIVE && t.pending.level == 1);
        dm_fsr_choice_cancel(&t);
        assert(dm_fsr_choice_equal(t.pending, c));
        dm_fsr_choice_default(&t);
        assert(t.pending.enabled && t.pending.domain == DM_FSR_SHARP_FIVE && t.pending.level == 2);
        assert(dm_fsr_choice_apply(&t) && dm_fsr_choice_equal(t.applied, t.pending));
    }
    for (int level5 = 0; level5 <= 4; ++level5) {
        assert(dm_fsr_choice_from_storage(0, 1, level5, &c));
        assert(!c.enabled && c.domain == DM_FSR_SHARP_FIVE && c.level == level5);
        assert(dm_fsr_choice_from_storage(2, 1, level5, &c));
        assert(c.enabled && c.domain == DM_FSR_SHARP_FIVE && c.level == level5);
    }
    assert(!dm_fsr_choice_from_storage(-2, -1, -1, &c));
    assert(!c.enabled && dm_fsr_choice_valid(c));
    assert(!dm_fsr_choice_from_storage(0, -2, -1, &c) && !c.enabled);
    assert(!dm_fsr_choice_from_storage(1, -1, 5, &c) && !c.enabled);
    assert(!dm_fsr_choice_from_storage(0, -1, -1, NULL));
    puts("PASS FSR mode compatibility and four-stop slider math");
    return 0;
}
