// Exercise the real page-key filter across a choice-page dismissal.
#include "../dm_padmode.c"
#include <assert.h>

static uint64_t frame = 100;
uint64_t dm_guest_frame(void) { return frame; }

int main(void) {
    g_cur = 1;
    uint64_t mask = DM_BTN_UP | DM_BTN_DOWN | DM_BTN_LEFT | DM_BTN_RIGHT | DM_BTN_A | DM_BTN_B;
    assert(!dm_padmode_page_keys(mask));
    assert(!dm_padmode_page_filter(0));
    assert(!dm_padmode_page_filter(DM_BTN_A));
    assert(dm_padmode_page_keys(mask) == DM_BTN_A);
    assert(!dm_padmode_page_filter(DM_BTN_A));
    assert(!dm_padmode_page_keys(mask)); // held A produces no second press
    assert(!dm_padmode_page_filter(0));
    assert(!dm_padmode_page_filter(DM_BTN_B));
    assert(dm_padmode_page_keys(mask) == DM_BTN_B);
    assert(dm_padmode_page_held() == DM_BTN_B);
    // The settings page keeps B in its base-page mask until release.
    ++frame;
    assert(!dm_padmode_page_keys(DM_BTN_A | DM_BTN_B));
    assert(!dm_padmode_page_filter(DM_BTN_B));
    assert(!dm_padmode_page_keys(DM_BTN_A | DM_BTN_B));
    assert(!dm_padmode_page_filter(0));
    assert(!dm_padmode_page_held());
    ++frame;
    dm_padmode_page_keys(0);
    assert(!dm_padmode_page_filter(0)); // filter observes the released state
    assert(dm_padmode_page_filter(DM_BTN_B) == DM_BTN_B);
    puts("PASS controller choice-page press and release filtering");
    return 0;
}
