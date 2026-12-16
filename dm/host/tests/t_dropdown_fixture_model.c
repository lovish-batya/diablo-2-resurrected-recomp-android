#include "../dm_dropdown_fixture_model.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    assert(dm_ddf_focus_step(-1, -1) == 4);
    for (int i = 0; i < 4; ++i) assert(dm_ddf_focus_step(i, 1) == i + 1);
    assert(dm_ddf_focus_step(4, 1) == -1);
    for (int i = 4; i > 0; --i) assert(dm_ddf_focus_step(i, -1) == i - 1);
    assert(dm_ddf_focus_step(0, -1) == 0);
    assert(dm_ddf_focus_step(-1, 1) == -1);
    assert(dm_ddf_focus_step(2, 0) == 2);
    assert(dm_ddf_focus_step(5, 1) == -1);
    assert(dm_ddf_focus_step(1, 2) == -1);
    for (int armed = 0; armed < 2; ++armed)
        for (int auth = 0; auth < 2; ++auth)
            for (int custom = 0; custom < 2; ++custom)
                for (int popup = 0; popup < 2; ++popup)
                    assert(dm_ddf_block_real_transaction(armed, auth, custom, popup) ==
                           (armed || (auth && custom && popup)));
    dm_dropdown_fixture s;
    dm_ddf_init(&s);
    assert(s.applied == 0 && s.pending == 0 && s.sync_display);
    assert(!dm_ddf_observe(&s, 2));
    assert(!dm_ddf_synced(&s, 1));
    assert(dm_ddf_synced(&s, 0));
    assert(dm_ddf_command(&s, DM_DDF_SET_B));
    assert(s.applied == 0 && s.pending == 1 && s.sync_display);
    assert(dm_ddf_synced(&s, 1));
    assert(!dm_ddf_observe(&s, 1)); // same display does not prove an event
    assert(dm_ddf_observe(&s, 0) && s.pending == 0);
    assert(dm_ddf_observe(&s, 4) && s.pending == 4);
    assert(dm_ddf_command(&s, DM_DDF_APPLY) && s.applied == 4);
    assert(dm_ddf_command(&s, DM_DDF_DEFAULT) && s.pending == 0);
    assert(dm_ddf_synced(&s, 0));
    assert(dm_ddf_command(&s, DM_DDF_DISCARD) && s.pending == 4);
    assert(dm_ddf_synced(&s, 4));
    dm_dropdown_fixture before = s;
    assert(!dm_ddf_command(&s, 99));
    assert(!dm_ddf_observe(&s, -1));
    assert(!dm_ddf_observe(&s, 5));
    assert(s.applied == before.applied && s.pending == before.pending &&
           s.displayed == before.displayed && s.sync_display == before.sync_display);
    puts("dropdown fixture model: ok");
    return 0;
}
