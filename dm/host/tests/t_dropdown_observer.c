#include "../dm_dropdown_observer.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    dm_dropdown_observer s = {0};
    assert(dm_dropdown_observer_sample(&s, 0, 0, -1));
    assert(!dm_dropdown_observer_sample(&s, 0, 0, -1));
    assert(dm_dropdown_observer_sample(&s, 1, 0, 0));
    assert(dm_dropdown_observer_sample(&s, 1, 1, 0));
    assert(dm_dropdown_observer_sample(&s, 1, 1, 1));
    assert(dm_dropdown_observer_sample(&s, 1, 0, 1));
    assert(dm_dropdown_observer_sample(&s, 1, 0, -1));
    assert(!dm_dropdown_observer_sample(&s, 0, 0, 1));
    assert(!dm_dropdown_observer_sample(&s, 1, 0, 3));
    assert(!dm_dropdown_observer_sample(&s, 1, 2, 0));
    for (int i = 0; i < 200; ++i)
        dm_dropdown_observer_sample(&s, 1, i % 2, 1);
    assert(s.emitted == 96);
    puts("PASS bounded dropdown observer");
    return 0;
}
