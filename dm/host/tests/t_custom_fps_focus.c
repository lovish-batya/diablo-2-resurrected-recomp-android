// Exercise the actual focus-target lookup without a running game.
#include "../dm_custom.c"
#include <assert.h>

int main(void) {
    uint64_t page[32] = {0}, box[32] = {0}, label[32] = {0};
    uint64_t children[] = {(uintptr_t)box, (uintptr_t)label};
    page[11] = (uintptr_t)children; page[12] = 2;
    box[1] = (uintptr_t)"TouchCustom_eco_fps_60";
    box[10] = 1;
    label[1] = (uintptr_t)"TouchCustom_eco_fps_60_Label";
    label[10] = 1;
    assert(fps_focus_target((uintptr_t)page, 3) == (uintptr_t)label);
    label[10] = 0;
    assert(fps_focus_target((uintptr_t)page, 3) == (uintptr_t)box);
    label[10] = 1;
    box[1] = (uintptr_t)"TouchCustom_eco_fps_120";
    label[1] = (uintptr_t)"TouchCustom_eco_fps_120_Label";
    assert(fps_focus_target((uintptr_t)page, 4) == (uintptr_t)label);
    assert(!fps_focus_target((uintptr_t)page, 0));
    assert(!fps_focus_target((uintptr_t)page, 5));
    puts("FPS focus target: ok");
    return 0;
}
