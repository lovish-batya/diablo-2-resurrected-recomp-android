#include "../dm_frontend_settings_guard.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    static const char *const names[] = {
        "SettingsPanel", "VideoOptionsPanel", "SoundOptionsPanel", "GameplayOptionsPanel"
    };
    uint64_t root[13] = {0}, panel[13] = {0}, children[] = {(uint64_t)(uintptr_t)panel};
    root[11] = (uint64_t)(uintptr_t)children;
    root[12] = 1;
    assert(!dm_frontend_auto_menu_allowed(0));
    for (unsigned i = 0; i < sizeof names / sizeof *names; ++i) {
        panel[1] = (uint64_t)(uintptr_t)names[i];
        *(uint8_t *)((uintptr_t)panel + 0x50) = 1;
        assert(!dm_frontend_auto_menu_allowed((uint64_t)(uintptr_t)root));
        *(uint8_t *)((uintptr_t)panel + 0x50) = 0;
        assert(dm_frontend_auto_menu_allowed((uint64_t)(uintptr_t)root));
    }
    panel[1] = (uint64_t)(uintptr_t)"CharacterSelectPanel";
    *(uint8_t *)((uintptr_t)panel + 0x50) = 1;
    assert(dm_frontend_auto_menu_allowed((uint64_t)(uintptr_t)root));
    root[12] = 257;
    assert(!dm_frontend_auto_menu_allowed((uint64_t)(uintptr_t)root));
    root[12] = 1; root[11] = 0;
    assert(!dm_frontend_auto_menu_allowed((uint64_t)(uintptr_t)root));
    root[12] = 0;
    assert(!dm_frontend_auto_menu_allowed((uint64_t)(uintptr_t)root));
    puts("PASS frontend auto-navigation options guard");
    return 0;
}
