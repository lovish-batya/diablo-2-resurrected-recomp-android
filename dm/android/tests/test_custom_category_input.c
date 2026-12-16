/* Exercise the actual Android queue/finger quiescence gate without a device. */
#define main dm_snapshot_original_main
#include "test_touch_snapshot.c"
#undef main

int main(void) {
    REQUIRE(dm_snapshot_original_main() == 0);
    fixture(1);
    REQUIRE(dm_android_touch_ui_change_begin());
    REQUIRE(!dm_android_touch_ui_change_begin());
    dm_android_touch_ui_change_end();
    tc.finger[0].active = 1;
    REQUIRE(!dm_android_touch_ui_change_begin());
    tc.finger[0].active = 0;
    head = 0; tail = 1;
    REQUIRE(!dm_android_touch_ui_change_begin());
    tail = head;
    fe_slot = 0;
    REQUIRE(!dm_android_touch_ui_change_begin());
    fe_slot = -1; ui_drag = 1;
    REQUIRE(!dm_android_touch_ui_change_begin());
    ui_drag = 0; cancel = 1;
    REQUIRE(!dm_android_touch_ui_change_begin());
    cancel = 0; resizing = 1;
    REQUIRE(!dm_android_touch_ui_change_begin());
    resizing = 0; focused = 0;
    REQUIRE(!dm_android_touch_ui_change_begin());
    focused = 1;
    REQUIRE(dm_android_touch_ui_change_begin());
    dm_android_touch_ui_change_end();
    puts("PASS category input quiescence gate");
    return 0;
}
