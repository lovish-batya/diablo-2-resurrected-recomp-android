#ifndef DM_FRONTEND_SETTINGS_GUARD_H
#define DM_FRONTEND_SETTINGS_GUARD_H

#include <stdint.h>
#include <string.h>

// The main-menu ribbon stays visible behind Options. Do not send an automatic
// character-list key into an options page (where X means Reset to Defaults).
// Read the current root's direct panel children, without retaining pointers.
// An unavailable or malformed root fails closed.
static inline int dm_frontend_auto_menu_allowed(uint64_t root) {
    if (!root) return 0;
    uint64_t children = *(uint64_t *)(uintptr_t)(root + 0x58);
    uint64_t count = *(uint64_t *)(uintptr_t)(root + 0x60);
    if (!children || !count || count > 256) return 0;
    static const char *const names[] = {
        "SettingsPanel", "VideoOptionsPanel", "SoundOptionsPanel", "GameplayOptionsPanel"
    };
    for (uint64_t i = 0; i < count; ++i) {
        uint64_t panel = *(uint64_t *)(uintptr_t)(children + i * 8);
        if (!panel || !*(uint8_t *)(uintptr_t)(panel + 0x50)) continue;
        const char *name = *(const char **)(uintptr_t)(panel + 8);
        if (!name) continue;
        for (unsigned j = 0; j < sizeof names / sizeof *names; ++j)
            if (!strcmp(name, names[j])) return 0;
    }
    return 1;
}

#endif
